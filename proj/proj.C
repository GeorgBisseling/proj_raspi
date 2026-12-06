#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <stddef.h>
#include <math.h>
#include <getopt.h>
#include <time.h>
#include "projtype.h"
#include "projgrph.h"
#include "projcalc.h"
#include "projfile.h"

vector INVALIDDOT(3,0.0,0.0,+1.0);

// must be global for tricompare
disttype* mindist;
disttype* maxdist;
disttype* avrdist;

// passed to qsort for sorting triangle index
int tricompare(const void *ti1 ,const void *ti2)
{
  static disttype   TRICOMPd1,TRICOMPd2;

  TRICOMPd1=avrdist[ *((int*)ti1) ];
  TRICOMPd2=avrdist[ *((int*)ti2) ];
  if (TRICOMPd1<TRICOMPd2) return  1;
  if (TRICOMPd1>TRICOMPd2) return -1;

  //TRICOMPd1=maxdist[ *((int*)ti1) ];
  //TRICOMPd2=maxdist[ *((int*)ti2) ];
  //if (TRICOMPd1<TRICOMPd2) return  1;
  //if (TRICOMPd1>TRICOMPd2) return -1;

  return             0;
}

static const struct option longopts[] =
  {
    {"dots",     required_argument, 0, 'd'},
    {"tris",     required_argument, 0, 't'},
    {"distance", required_argument, 0, 'D'},
    {"help",     no_argument,       0, 'h'},
    {0,0,0,0}
  };

static int paintframe=0;


static int ignxerr(Display*d,XErrorEvent*e)
{ (void)d; fprintf(stderr,"DBG xerror caught: code=%d req=%d\n",e->error_code,e->request_code); return 0; }

static void writeppm(XImage*im,const char*fn)
{
  FILE* pf=fopen(fn,"wb");
  if(!pf) return;
  int yy,xx;
  fprintf(pf,"P6\n%d %d\n255\n",im->width,im->height);
  for(yy=0;yy<im->height;yy++)
    for(xx=0;xx<im->width;xx++){
      unsigned long p=XGetPixel(im,xx,yy);
      unsigned char rgb[3];
      rgb[0]=(p>>16)&0xff; rgb[1]=(p>>8)&0xff; rgb[2]=p&0xff;
      fwrite(rgb,1,3,pf);
    }
  fclose(pf);
  printf("wrote %s\n",fn); fflush(stdout);
}

int main(int argc , char **argv)
{
  unsigned long *idx;
  vector* dt;
  vector* vdt;
  tri*    tr;
  vector* nv;
  unsigned long dtcount;
  unsigned long trcount;

  const char *dtfname="data/testbild.dot";
  const char *trfname="data/testbild.tri";
  unsigned long i;
  const char *errmsg;
  vector vx(3),vy(3),vz(3),eye(3),trans(3);
  matrix wtov(3),vtow(3);
  double focus;
  double phi,theta;
  double dist=40;
  int steps=40;
  bool local_rendering=false;   /* -s: animation frames over 0..2pi (default 40, as the old 0.05pi increment) */
  bool sdl_mode=false;          /* -g: SDL3 backend instead of X11 (implies local rendering) */
  double mindistmin,mindistmax,avrdistmin,avrdistmax,maxdistmin,maxdistmax;
  unsigned long piccount;

  // Xvars
  Display* dpy;
  int      scr;
  GC       gc;
  Window paintwin;
  Colormap cmap;
  int pixcol[64];
  Pixmap pmap;

  // command line options
  {
    int c;
    while ( (c=getopt_long(argc,argv,"d:t:D:s:hLg",longopts,NULL)) != -1 )
      switch (c)
        {
        case 'd': dtfname = optarg;
                  break;
        case 't': trfname = optarg;
                  break;
        case 's': if (1!=sscanf(optarg,"%d",&steps) || steps<1)
                    { fprintf(stderr,"bad --steps: %s\n",optarg);
                      return 1; }
                        break;
        case 'D': if (1!=sscanf(optarg,"%lg",&dist))
                    { fprintf(stderr,"bad --distance: %s\n",optarg);
                      return 1; }
                  break;
        case 'L': local_rendering=true;break;
        case 'g': sdl_mode=true;break;
        case 'h': printf("usage: %s [-d dotsfile] [-t trifile] [-D viewingdistance] [-s steps] [-L] [-g]\n",argv[0]);
        printf("   -L  lokale Rasterung: selbst berechnet, 1 XPutImage pro Frame\n");
        printf("   -g  SDL3-Backend: lokales Rendering, Fenster+Present ohne X11\n");
        printf("Umgebungsvariablen:\n");
        printf("   SDL_VIDEO_DRIVER   SDL3-Fensterbackend: x11, wayland, kmsdrm, ... (nur mit -g)\n");
        printf("   SDL_RENDER_DRIVER  SDL3-Renderer:     opengl, vulkan, software, ... (nur mit -g)\n");
        printf("   PROJDUMP=1         schreibt /tmp/render_NN.ppm und /tmp/win_NN.ppm (Frame 5 und 21)\n");
        printf("   PROJHOLD=N         Fenster am Ende N Sekunden offenhalten\n");
        printf("   PROJDIRECT=1       X-Pfad: direkt ins Fenster malen statt in den Pixmap (Debug)\n");
                  return 0;
        default : return 1;
        }
  }

  // read number of dots and dots themself
  if (0!=(errmsg=ReadDots(dtfname,dtcount,dt)))
    {
      printf("%s",errmsg);
      return 1;
    }
  // dito for triangles
  if (0!=(errmsg=ReadTriangles(trfname,trcount,tr)))
    { 
      printf("%s",errmsg);
      return 1;
    }
  // alloc mem for this and that:
  idx         = (unsigned long*) calloc(trcount,sizeof(*idx));
  vdt         = new              vector[dtcount];
  nv          = new              vector[trcount];
  mindist     = (disttype*)        calloc(trcount,sizeof(disttype));
  maxdist     = (disttype*)        calloc(trcount,sizeof(disttype));
  avrdist     = (disttype*)        calloc(trcount,sizeof(disttype));

  // enough Mem ?
  if ( !idx || !vdt || !mindist || !maxdist || !avrdist )
    {
      printf("Out of Mem\r\n");
      return 1;
    }

  printf("dtcount:%lu trcount:%lu\r\n",dtcount,trcount);

  // Graphics Mode and Palette:
  // SetModeAndPalette();

  // get a Connection to XServer, a Window paintwin with BStore  and select Mouse Clicks
  if (!sdl_mode)
  {
    XSetWindowAttributes a;
    int                  mask;
    unsigned long        color;
    XColor               hard;

    dpy=XOpenDisplay(NULL);
    XSetErrorHandler(ignxerr);
    if (dpy==NULL)
      { printf("No Connection to XServer.\n");
	exit(1);
      }
    scr=DefaultScreen(dpy);
    a.bit_gravity=NorthWestGravity;
    a.win_gravity=NorthWestGravity;
    a.background_pixel=BlackPixel(dpy,scr);
    a.event_mask=0;
    a.override_redirect=False;
    mask=  CWBitGravity | CWWinGravity 
      | CWOverrideRedirect | CWBackPixel ;
    paintwin=XCreateWindow(dpy,RootWindow(dpy,scr),100,400,
			   XWINX,XWINY,
			   0,
			   DefaultDepth(dpy,scr),InputOutput,
			   CopyFromParent,mask,&a);
    XMapWindow(dpy,paintwin);
    XFlush(dpy);
    printf("paintwinID:%lu\n",paintwin);
    cmap=DefaultColormap(dpy,scr);
    gc=XCreateGC(dpy,paintwin,0,NULL);
    for(color=0;color<64;color++)
      {
	hard.flags=0xff;
	hard.red=hard.green=hard.blue=(color << 10);
	//hard.red=(color <<12);
	//hard.blue=(color<<9);
	XAllocColor(dpy,cmap,&hard);
	pixcol[color]=hard.pixel;
      }
    pmap=XCreatePixmap(dpy,paintwin,
		       XWINX,XWINY,
		       DefaultDepth(dpy,scr));

    XSetLineAttributes(dpy,gc,2,LineSolid,CapButt,JoinMiter);
  }
  if (sdl_mode)
    {
      dpy=NULL; scr=0; paintwin=0; gc=NULL; cmap=0; pmap=0;
      /* palette: matches XAllocColor on a TrueColor visual exactly (probe: comp=color*4) */
      for(int color=0;color<64;color++)
        { int comp=(int)color*4; pixcol[color]=(comp<<16)|(comp<<8)|comp; }
      if (SDLBackendInit(pixcol))
        { printf("SDL3 backend unavailable (binary built without libsdl3?)\n"); return 1; }
    }

  // Calc nv
  printf("calc %lu normals\n",trcount);
  for(i=0;i<trcount;i++)
    { 
      nv[i]=   (dt[ tr[i].p[1] ] - dt[tr[i].p[0]]).getuni()
	%
          (dt[ tr[i].p[2] ] - dt[tr[i].p[0]]).getuni()
	    ;
      if (0==(i % 100)) { printf("%8lu\r",i);fflush(stdout); }
    }
  // initialize triangle index
  for(i=0;i<trcount;i++) idx[i]=i; // only one time needed

  piccount=0;
  struct timespec t_start,t_end;   /* FPS-Messung nur ueber die Mal-Schleife */
  clock_gettime(CLOCK_MONOTONIC,&t_start);
  for(phi=0.0;phi<=2.0*M_PI+1e-9;phi+=(2.0*M_PI/steps)) // -s steps over full range
    {

      focus=1.5;

      theta=0.1*M_PI+phi/5.0;

      PolarToKart(vz,1.0,phi,theta);
      BaseFromZ(vx,vy,vz);
      

      eye=dist*vz;

      vtow.setcolvec(0,vx);
      vtow.setcolvec(1,vy);
      vtow.setcolvec(2,vz);
      
      // wtov=vtow.inverted();
      
      vtow.getDETandINV	(wtov);

      trans=wtov*eye;

      // transform
      printf("%20s\r","transform");fflush(stdout);   
      TransformDots(dtcount,dt,vdt,wtov,trans);
      // Calc Distances of Triangles to EyePoint use only z-Coordinate of already transformed points
      printf("%20s\r","calc dist");fflush(stdout);
      CalcDistTriToEye(trcount,tr,dtcount,vdt,eye,
		       mindist,mindistmin,mindistmax,
		       avrdist,avrdistmin,avrdistmax,
		       maxdist,maxdistmin,maxdistmax  );
      // sort triangles
      printf("%20s\r","sort");fflush(stdout);
      qsort( idx,trcount,sizeof(*idx),tricompare);
      // project
      printf("%20s\r","project");fflush(stdout);
      ProjectDotsToPlane(dtcount,vdt,focus);
      // paint
      printf("%20s\r","paint");fflush(stdout);
      paintframe++;
      PaintToRegion(dpy,
		    (getenv("PROJDIRECT") ? paintwin : (Window)pmap),  
		    gc,
		    cmap,
		    pixcol,
		    2.0,2.0,                 // height,with
		    32.0,32.0,           // anglecolor, distcolor sum=64
		    vz,                  // light
		    dtcount,vdt,         // dots
		    trcount,tr,          // triangles
		    nv,                  // normvectors
		    idx,                 // dist.-ordered triangle index
		    vz,
		    // for visibility-check via
		    // surface orientation of triangles (not yet)
		    (sdl_mode?RB_LOCAL_SDL:(local_rendering?RB_LOCAL_X:RB_XPRIM))  // Backend-Wahl
		    );
      printf("%20s\r","blit");fflush(stdout);
      if (sdl_mode)
        {
          const char* sdump=NULL; char sdn[64];
          if (getenv("PROJDUMP") && (paintframe==5 || paintframe==21))
            { snprintf(sdn,sizeof sdn,"/tmp/win_%02d.ppm",paintframe); sdump=sdn; }
          SDLBackendPresent(sdump);
        }
      else
        {
          XFlush(dpy);
          if (!getenv("PROJDIRECT"))
            XCopyArea(dpy,pmap,paintwin,gc,0,0,XWINX,XWINY,0,0);
        }
      if (!sdl_mode && getenv("PROJDUMP") && (paintframe==5 || paintframe==21)) {
        XFlush(dpy);
        if (!getenv("PROJDIRECT")) /* pixmap wird nur gefuellt, wenn nicht direct gemalt wird */
        {
          XImage* im=XGetImage(dpy,pmap,0,0,XWINX,XWINY,AllPlanes,ZPixmap);
          if (im)
          {
            FILE* pf; char fn[64];
            snprintf(fn,sizeof fn,"/tmp/render_%02d.ppm",paintframe);
            if ((pf=fopen(fn,"wb")))
            {
              int yy,xx;
              fprintf(pf,"P6\n%d %d\n255\n",im->width,im->height);
              for(yy=0;yy<im->height;yy++)
                for(xx=0;xx<im->width;xx++)
                {
                  unsigned long p=XGetPixel(im,xx,yy);
                  unsigned char rgb[3];
                  rgb[0]=(p>>16)&0xff; rgb[1]=(p>>8)&0xff; rgb[2]=p&0xff;
                  fwrite(rgb,1,3,pf);
                }
              fclose(pf);
              printf("wrote %s\n",fn);
            }
            XDestroyImage(im);  /* raumt immer auf, fopen-hin oder her */
          }
          else printf("dump XGetImage FAILED\n");
        }
        XImage* iw=XGetImage(dpy,paintwin,0,0,XWINX,XWINY,AllPlanes,ZPixmap);
        if (iw)
        {
          char wf[64];
          snprintf(wf,sizeof wf,"/tmp/win_%02d.ppm",paintframe);
          writeppm(iw,wf);
          XDestroyImage(iw);    /* raumt immer auf, Schreiben hin oder her */
        }
        else printf("window XGetImage FAILED\n");
        fflush(stdout);
      }

      if (!sdl_mode) XFlush(dpy);
      // inc piccount
      printf("\npicture:%8lu\n",++piccount);fflush(stdout);

      // enable to get screendumps
      if(0)
	{
	  char cmd[200];
	  // using ImageMagick:
	  // sprintf(cmd, "import -compress RunlengthEncoded -colorspace GRAY -scene %lu -window %lu pictures/picture%04lu.png", piccount,paintwin,piccount);

	  // using the old fashioned xwd (from package x11-apps):
	  // sprintf(cmd, "xwd -id %u -out pictures/somb%04u.xwd", paintwin, piccount);

	  printf("\n%s",cmd);fflush(stdout);

	  system(cmd);
	  printf(" DONE \n");fflush(stdout);
	}

    }// end of for any parameter

  clock_gettime(CLOCK_MONOTONIC,&t_end);
  {
    double dt=(double)(t_end.tv_sec-t_start.tv_sec)
             +1e-9*(double)(t_end.tv_nsec-t_start.tv_nsec);
    if (dt>0.0)
      printf("rendered %d pictures in %.2f s -> %.1f fps\n",
             paintframe,dt,(double)paintframe/dt);
    fflush(stdout);
  }

  { const char* h=getenv("PROJHOLD");
    if (h) { int s=atoi(h); if(s>0){ printf("holding window %d s\n",s); fflush(stdout);
             if (sdl_mode) SDLBackendHold(s); else sleep(s); } }
  }
  if (sdl_mode) SDLBackendQuit();
  return 0;
}







