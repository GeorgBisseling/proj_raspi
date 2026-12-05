#include "projgrph.h"
#include <stdlib.h>
#include <math.h>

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
	      bool           local_rendering
	      )
{
  unsigned long i,j;
  double        color;
  double        GRSIZEX,GRSIZEY,GRSIZEX2,GRSIZEY2;
  double        scalex,scaley;
  short         *vdtx,*vdty;
  vector        mlight;
  XPoint	      points[4];

  static unsigned int* fbuf=NULL;   // Zielbuffer der lokalen Rasterung
  static XImage*       img=NULL;
  if (local_rendering && DefaultDepth(dpy,DefaultScreen(dpy))<24)
  {
    static int warned=0;
    if (!warned)
      { printf("local_rendering needs TrueColor (depth>=24), falling back to X primitives\n");
        warned=1; }
    local_rendering=0;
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
      {
        fbuf=(unsigned int*)calloc((size_t)XWINX*XWINY,sizeof(unsigned int));
        img=XCreateImage(dpy,DefaultVisual(dpy,DefaultScreen(dpy)),
                         DefaultDepth(dpy,DefaultScreen(dpy)),ZPixmap,0,
                         (char*)fbuf,XWINX,XWINY,32,0);
      }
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
      if (local_rendering)
        fill_triangle(fbuf,XWINX,XWINY,points,(unsigned int)pixcol[(int)color]);
      else
      {
        XSetForeground(dpy,gc,pixcol[(int)color]);
        XFillPolygon(dpy,R,gc,points,3,Convex,CoordModeOrigin);
      }
      // XDrawLines  (dpy,R,gc,points,4       ,CoordModeOrigin);
      // XDrawPoint  (dpy,R,gc,points[0].x,points[0].y);
    }// for i

  // lokales Rendering liefert pro Frame genau EINEN X-Request
  if (local_rendering)
    XPutImage(dpy,R,gc,img,0,0,0,0,XWINX,XWINY);

  free(vdtx);free(vdty);
}// PaintToRegion

////////////////////////////////////////////////////////////////////////////
void SetModeAndPalette()
{

  // allocate some colors

}

