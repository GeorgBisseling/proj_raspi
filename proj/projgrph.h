#ifndef _PROJGRPH_H
#define _PROJGRPH_H

#include <stdio.h>
// #include <std.h>
// #include <graphics.h>
#include <math.h>
#include "projtype.h"

#define min(a,b) ( (a>b) ? b : a )
#define max(a,b) ( (a>b) ? a : b )
#define SQR(A) ((A)*(A))
#define TOL    ((double)1.0E-3)

/* Backend switch for PaintToRegion:
   RB_XPRIM     : X11 primitives (XFillPolygon)      - original path, untouched
   RB_LOCAL_X   : own rasterizer into fbuf + XPutImage (-L)
   RB_LOCAL_SDL : own rasterizer into fbuf + SDL3 present (-g), no X11 */
enum render_backend { RB_XPRIM=0, RB_LOCAL_X=1, RB_LOCAL_SDL=2 };

////////////////////////////////////////////////////////////////////////////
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
              tri*           tri, 
              vector*        nv,
              unsigned long *idx,
              vector         vz,
              int            backend        /* see enum render_backend */
             );

/* Frame-Dump nach PPM; Muster mit genau einem %d, Atmung nach Stellenzahl
   von total; Pixelquelle je Backend: fbuf (-L,-g) bzw. XGetImage (X-Pfad) */
enum dump_target { DS_PRIMARY=0, DS_WINDOW=1 };
void DumpFrame(int backend,Display*dpy,Window pri,Window win,
               const char* pattern,int frame,int total,int target);

#ifdef USE_SDL3
////////////////////////////////////////////////////////////////////////////
/* SDL3 backend (-g), implemented in projgrph.C */
int  SDLBackendInit(int pixcol[64]);
void SDLBackendPresent(const char* dumpfn);   /* dumpfn != NULL: readback to PPM */
void SDLBackendHold(int seconds);
void SDLBackendQuit(void);
#else
static inline int  SDLBackendInit(int*p){ (void)p; return 1; }
static inline void SDLBackendPresent(const char*d){ (void)d; }
static inline void SDLBackendHold(int s){ (void)s; }
static inline void SDLBackendQuit(void){}
#endif

////////////////////////////////////////////////////////////////////////////
void SetModeAndPalette();


#endif














