#include "projgrph.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef USE_SDL3
#include <SDL3/SDL.h>
static SDL_Window*   sdl_win=NULL;
static SDL_Renderer* sdl_ren=NULL;
static SDL_Texture*  sdl_tex=NULL;
#endif

static unsigned int* fbuf=NULL;   // Zielbuffer der lokalen Rasterung (file-static: X- und SDL-Pfad)
static XImage*       img=NULL;

/* A3: flacher Scanline-Dreieckfueller fuer lokale Berechnung.
   Argb ist ein TrueColor-Pixelfeldwert, z.B. aus pixcol[]. */
static void
fill_triangle(unsigned int* buf,int w,int h,const XPoint* p,unsigned int argb)
{
  XPoint a=p[0],b=p[1],c=p[2];
  if (a.y>b.y){XPoint t=a;a=b;b=t;}
  if (b.y>c.y){XPoint t=b;b=c;c=t;}
  if (a.y>b.y){XPoint t=a;a=b;b=t;}
  if (a.y>=h || c.y<0 || a.y==c.y) return;
  for (int y=a.y;y<=c.y;y++)
  {
    if (y<0 || y>=h) continue;
    double t1=((double)(y-a.y))/((double)(c.y-a.y));      // lange Kante a->c
    double x1=(double)a.x+t1*((double)(c.x-a.x));
    double x2;
    if (y<b.y)                                            // kurze Kante a->b
      { if (b.y==a.y) x2=(double)a.x;
        else { double t=((double)(y-a.y))/((double)(b.y-a.y));
               x2=(double)a.x+t*((double)(b.x-a.x)); } }
    else                                                  // kurze Kante b->c
      { if (c.y==b.y) x2=(double)c.x;
        else { double t=((double)(y-b.y))/((double)(c.y-b.y));
               x2=(double)b.x+t*((double)(c.x-b.x)); } }
    int xl=(int)ceil(min(x1,x2)-0.5), xr=(int)floor(max(x1,x2)-0.5);
    if (xl<0) xl=0; if (xr>=w) xr=w-1;
    unsigned int* row=buf+(size_t)y*w;
    for (int x=xl;x<=xr;x++) row[x]=argb;
  }
}

/* A3b: Bresenham-Linienrasterer fuer index-degenerierte Dreiecke
   (Polylinien-/Punktprimitiven, z.B. calctime-Attraktordaten). */
static void
draw_line(unsigned int* buf,int w,int h,const XPoint* p0,const XPoint* p1,unsigned int argb)
{
  int x=p0->x,y=p0->y;
  int x1=p1->x,y1=p1->y;
  int dx=abs(x1-x), sx=x<x1?1:-1;
  int dy=-abs(y1-y), sy=y<y1?1:-1;
  int err=dx+dy;
  for (;;)
  {
    if (x>=0 && x<w && y>=0 && y<h) buf[(size_t)y*w+x]=argb;
    if (x==x1 && y==y1) break;
    int e2=2*err;
    if (e2>=dy){ err+=dy; x+=sx; }
    if (e2<=dx){ err+=dx; y+=sy; }
  }
}

////////////////////////////////////////////////////////////////////////////
/* SDL3-Backend (-g): Fenster + Present des lokalen Rasterbuffers, ohne X11.
   XRGB8888 entspricht dem TrueColor-Pixel-Layout von pixcol[] (comp<<16|comp<<8|comp). */
#ifdef USE_SDL3
static void writesdlppm(SDL_Surface* s,const char* fn)
{
  FILE* pf=fopen(fn,"wb");
  if(!pf) return;
  fprintf(pf,"P6\n%d %d\n255\n",s->w,s->h);
  for(int yy=0;yy<s->h;yy++)
    for(int xx=0;xx<s->w;xx++)
    {
      Uint8 r=0,g=0,b=0,a=0;
      SDL_ReadSurfacePixel(s,xx,yy,&r,&g,&b,&a);
      unsigned char rgb[3]; rgb[0]=r; rgb[1]=g; rgb[2]=b;
      fwrite(rgb,1,3,pf);
    }
  fclose(pf);
  printf("wrote %s\n",fn); fflush(stdout);
}

int SDLBackendInit(int pixcol[64])
{
  (void)pixcol;
  if (!SDL_Init(SDL_INIT_VIDEO))
    { fprintf(stderr,"SDL_Init: %s\n",SDL_GetError()); return 1; }
  /* SDL3: Texture-Skalierung steht per Default auf NEAREST -> 1:1 pixelgenau */
  // HIDDEN: der X11-Backend legt das Fenster ggf. mit anderem Visual neu an, wenn der
  // GL-Renderer init wird -> erst danach zeigen, dann sieht man nur EIN Fenster
  sdl_win=SDL_CreateWindow("proj",XWINX,XWINY,SDL_WINDOW_HIDDEN);
  if (!sdl_win)
    { fprintf(stderr,"SDL_CreateWindow: %s\n",SDL_GetError()); return 1; }
  sdl_ren=SDL_CreateRenderer(sdl_win,NULL);
  if (!sdl_ren)
    { fprintf(stderr,"SDL_CreateRenderer: %s\n",SDL_GetError()); return 1; }
  sdl_tex=SDL_CreateTexture(sdl_ren,SDL_PIXELFORMAT_XRGB8888,
                            SDL_TEXTUREACCESS_STREAMING,XWINX,XWINY);
  if (!sdl_tex)
    { fprintf(stderr,"SDL_CreateTexture: %s\n",SDL_GetError()); return 1; }
  SDL_ShowWindow(sdl_win);
  printf("SDL3 backend selected: video='%s' render='%s'\n",
         SDL_GetCurrentVideoDriver()?SDL_GetCurrentVideoDriver():"(none)",
         SDL_GetRendererName(sdl_ren)?SDL_GetRendererName(sdl_ren):"(none)");
  fflush(stdout);
  return 0;
}

void SDLBackendPresent(const char* dumpfn)
{
  if (!sdl_tex) return;
  SDL_UpdateTexture(sdl_tex,NULL,fbuf,XWINX*(int)sizeof(unsigned int));
  SDL_RenderTexture(sdl_ren,sdl_tex,NULL,NULL);
  if (dumpfn) /* Readback VOR RenderPresent: nachher ist der Backbuffer nicht garantiert */
    {
      SDL_Surface* s=SDL_RenderReadPixels(sdl_ren,NULL);
      if (s) { writesdlppm(s,dumpfn); SDL_DestroySurface(s); }
      else   { printf("SDL_RenderReadPixels FAILED: %s\n",SDL_GetError()); }
    }
  SDL_RenderPresent(sdl_ren);
  SDL_Event e;
  while (SDL_PollEvent(&e)) { } /* Fenster reagiert waehrend der Animation */
}

void SDLBackendHold(int seconds)
{
  Uint64 until=SDL_GetTicks()+(Uint64)seconds*1000;
  int running=1;
  while (running && SDL_GetTicks()<until)
    {
      SDL_Event e;
      while (SDL_WaitEventTimeout(&e,100))
        if (e.type==SDL_EVENT_QUIT || e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)
          running=0;
    }
}

void SDLBackendQuit(void)
{
  if (sdl_tex) SDL_DestroyTexture(sdl_tex);
  if (sdl_ren) SDL_DestroyRenderer(sdl_ren);
  if (sdl_win) SDL_DestroyWindow(sdl_win);
  sdl_tex=NULL; sdl_ren=NULL; sdl_win=NULL;
  SDL_Quit();
}
#endif /* USE_SDL3 */

void
PaintToRegion(Display*       dpy,
	      Window         R,
	      GC             gc,
	      Colormap       cmap,
	      int*           pixcol,
              double         height,
              double         width,
              double         anglecolor,
              double         distcolor,
              vector         light,
              unsigned long  dtcount,
              vector*        vdt,
              unsigned long  trcount,
              tri*           tr, 
              vector*        nv,
              unsigned long *idx,
              vector         vz,
	      int            backend
	      )
{
  bool local_rendering = (backend!=RB_XPRIM);
  unsigned long i,j;
  double        color;
  double        GRSIZEX,GRSIZEY,GRSIZEX2,GRSIZEY2;
  double        scalex,scaley;
  short         *vdtx,*vdty;
  vector        mlight;
  XPoint	      points[4];

  if (backend==RB_LOCAL_X && DefaultDepth(dpy,DefaultScreen(dpy))<24)
  {
    static int warned=0;
    if (!warned)
      { printf("local_rendering needs TrueColor (depth>=24), falling back to X primitives\n");
        warned=1; }
    local_rendering=false; backend=RB_XPRIM;
  }
  // Clear Drawable
  if (!local_rendering)
  {
    XSetFunction  (dpy,gc,GXcopy);
    XSetForeground(dpy,gc,pixcol[0]);
    XFillRectangle(dpy,R,gc,0,0,XWINX,XWINY);
  }
  else
  {
    if (!fbuf)
      fbuf=(unsigned int*)calloc((size_t)XWINX*XWINY,sizeof(unsigned int));
    if (backend==RB_LOCAL_X && !img)
      img=XCreateImage(dpy,DefaultVisual(dpy,DefaultScreen(dpy)),
                       DefaultDepth(dpy,DefaultScreen(dpy)),ZPixmap,0,
                       (char*)fbuf,XWINX,XWINY,32,0);
    for (int i=0;i<XWINX*XWINY;i++) fbuf[i]=(unsigned int)pixcol[0];
  }

  // get pixelsize of Drawable GR.....
  GRSIZEX=XWINX;GRSIZEY=XWINY;GRSIZEX2=XWINX/2;GRSIZEY2=XWINY/2;

  scalex= (GRSIZEX-1) / (width); scaley= (GRSIZEY-1) / (height);

  // calc point x-, y-Coo into temp array:
  vdtx=(short*)calloc(dtcount,sizeof(*vdtx));
  vdty=(short*)calloc(dtcount,sizeof(*vdty));

  if ( (vdtx==0)||(vdty==0) )
    {
      printf("Out of Mem\r\n");
      exit(1);
    }


  for(i=0;i<dtcount;i++)
    {
      //    double tmp; 
      //    if ( (*vdtp)!=INVALIDDOT )
      //      {
      //       tmp=(short)(GRSIZEX2+scalex* (double)vdt[i][0]) ;
      //       if (fabs(tmp) < ((double)32000) ) vdtx[i]=(short)tmp;
      //       else                              vdtx[i]=32000;
      //       
      //       tmp=(short)(GRSIZEY2-scaley* (double)vdt[i][1]) ;
      //       if (fabs(tmp) < ((double)32000) ) vdty[i]=(short)tmp;
      //       else                              vdty[i]=32000;
      //      }
      //    else
      //      {
      //       vdtx[i]=32000;
      //       vdty[i]=32000;
      //      }
      vdtx[i]=(short)(GRSIZEX2+scalex* (double)vdt[i][0]) ;
      vdty[i]=(short)(GRSIZEY2-scaley* (double)vdt[i][1]) ;


    }// for i ... calc into array


  // paint:

  mlight=-1.0*light;


  for(j=0;j<trcount;j++) 
    {
      i=idx[j];
      // if ( (vz*nv[i])<0 ) continue; // paint front only    

      points[0].x=vdtx[ tr[i].p[0] ];	points[0].y=vdty[ tr[i].p[0] ];
      points[1].x=vdtx[ tr[i].p[1] ];	points[1].y=vdty[ tr[i].p[1] ];
      points[2].x=vdtx[ tr[i].p[2] ];	points[2].y=vdty[ tr[i].p[2] ];
      // for XDrawLines(...
      points[3].x=points[0].x;		points[3].y=points[0].y;

      // calculate color
      color = distcolor * ((double)j) / ((double)trcount);
      color+= anglecolor* max( nv[i]*light , nv[i]*mlight );
      if (color< 1.0) color= 1.0;
      else {if (color>63.0) color=63.0;}
      // die Aufspaltung erfolgt erst hier, an der Ausgabe selbst:
      // Index-degenerierte Dreiecke sind Polylinien-/Punktprimitiven
      // (calctime-Attraktordaten): Fuellen ergaebe nichts, also mit
      // Linien-/Punktprimitiven malen (die verworfene XDrawLines-Variante).
      int degen = (tr[i].p[0]==tr[i].p[1] || tr[i].p[1]==tr[i].p[2] || tr[i].p[0]==tr[i].p[2]);
      int pointlike = (tr[i].p[0]==tr[i].p[1] && tr[i].p[1]==tr[i].p[2]);
      if (local_rendering)
      {
        if (pointlike) draw_line(fbuf,XWINX,XWINY,&points[0],&points[0],(unsigned int)pixcol[(int)color]);
        else if (degen) draw_line(fbuf,XWINX,XWINY,&points[0],&points[2],(unsigned int)pixcol[(int)color]);
        else fill_triangle(fbuf,XWINX,XWINY,points,(unsigned int)pixcol[(int)color]);
      }
      else
      {
        XSetForeground(dpy,gc,pixcol[(int)color]);
        if (pointlike) XDrawPoint(dpy,R,gc,points[0].x,points[0].y);
        else if (degen) XDrawLines(dpy,R,gc,points,4,CoordModeOrigin);
        else XFillPolygon(dpy,R,gc,points,3,Convex,CoordModeOrigin);
	// XDrawLines  (dpy,R,gc,points,4       ,CoordModeOrigin);
	// XDrawPoint  (dpy,R,gc,points[0].x,points[0].y);
      }
    }// for i

  // lokales Rendering mit X-Praesentation liefert pro Frame genau EINEN X-Request
  if (backend==RB_LOCAL_X)
    XPutImage(dpy,R,gc,img,0,0,0,0,XWINX,XWINY);

  free(vdtx);free(vdty);
}// PaintToRegion

////////////////////////////////////////////////////////////////////////////
// Frame-Dumps: -w und PROJDUMP laufen hier zusammen, die modusabhaengige
// Pixelquelle liegt direkt bei den Zustandsgroessen (fbuf, dpy, Drawables):
//   RB_LOCAL_X / RB_LOCAL_SDL : fbuf (== Fensterinhalt, MD5-verifiziert)
//   RB_XPRIM                  : XGetImage auf Pixmap (pri) bzw. Fenster (win)
static void writeppm_px(const unsigned int* px,const char* fn,int w,int h)
{
  FILE* pf=fopen(fn,"wb");
  if (!pf) { fprintf(stderr,"dump: kann %s nicht oeffnen\n",fn); return; }
  fprintf(pf,"P6\n%d %d\n255\n",w,h);
  for (int i=0;i<w*h;i++)
    { unsigned char rgb[3];
      unsigned int p=px[i];
      rgb[0]=(p>>16)&0xff; rgb[1]=(p>>8)&0xff; rgb[2]=p&0xff;
      fwrite(rgb,1,3,pf); }
  fclose(pf);
  printf("wrote %s\n",fn); fflush(stdout);
}

void DumpFrame(int backend,Display* dpy,Window pri,Window win,
               const char* pattern,int frame,int total,int target)
{
  char fmt[480],fn[512];
  int fw=0,width=1;
  for (int t=total;t>=10;t/=10) width++;          // Atmung: Stellen der Gesamtzahl
  for (const char* s=pattern;*s;)
    if (*s=='%')
      { int n=snprintf(fmt+fw,sizeof(fmt)-fw,"%%0%dd",width);
        if (n<0 || fw+n>=(int)sizeof(fmt)) { fprintf(stderr,"dump: Muster zu lang\n"); return; }
        fw+=n; s+=2; }
    else fmt[fw++]=*s++;
  fmt[fw]=0;
  snprintf(fn,sizeof fn,fmt,frame);
  if (!strstr(fn,".ppm")) strncat(fn,".ppm",sizeof(fn)-strlen(fn)-1);

  if (backend!=RB_XPRIM)
    { if (fbuf) writeppm_px(fbuf,fn,XWINX,XWINY);
      else fprintf(stderr,"dump: fbuf fehlt\n");
      return; }

  XFlush(dpy);
  XImage* im=XGetImage(dpy,(target==DS_WINDOW)?win:pri,0,0,XWINX,XWINY,AllPlanes,ZPixmap);
  if (!im) { fprintf(stderr,"dump: XGetImage FAILED (%s)\n",fn); return; }
  int W=im->width,H=im->height;
  unsigned int* px=(unsigned int*)malloc(sizeof(unsigned int)*W*H);
  if (!px) { XDestroyImage(im); fprintf(stderr,"dump: kein Speicher\n"); return; }
  for (int yy=0;yy<H;yy++)
    for (int xx=0;xx<W;xx++) px[yy*W+xx]=(unsigned int)XGetPixel(im,xx,yy);
  writeppm_px(px,fn,W,H);
  free(px);
  XDestroyImage(im);   /* raumt immer auf, fopen-hin oder her */
}

////////////////////////////////////////////////////////////////////////////
void SetModeAndPalette()
{

  // allocate some colors

}

