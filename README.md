proj_raspi
==========

3D function surfaces using homogeneous coordinates for the Raspberry Pi

First "make" the linear algebra routines in tools/optmath.

Then go to proj and "make". See the first pictures by typing "./proj".

You may have to install the following packets and some more to compile this:
x11proto-core-dev
x11proto-input-dev
x11proto-kb-dev
x11proto-render-dev
x11proto-xext-dev
libx11-dev
libsdl3-dev   (optional, enables the -g backend)


The 3D models live in proj/data.

The programs to calculate the 3D models live in proj/calc.

When I did this back in 1994 I did not even think about publishing this on the internet...

It is 2026 an I did some clean ups and improvements to control the program via command line arguments.

The program should now work not only on 32 bit and 64 bit Raspberry Pis but on any linux box with X11 (or X11 compatibility over Wayland).

WSL should also be fine.

New on the SDL3 branch: the -g flag runs the local renderer through SDL3 (window and
present without any X11 connection). Make picks the backend up automatically via
pkg-config: with libsdl3-dev installed, -g is available; without it the program
builds and runs exactly as before. Frames rendered through -g are bit-identical to
the -L reference frames. This is the portable path to Wayland, Windows and KMS/DRM.

Also new on the SDL3 branch: "-w /path/pic_%d" writes one PPM file per rendered frame
in every render mode (-g, -L and the X11 primitives path). The single %d in the path
becomes the frame number, padded to the digit count of the total number of frames
(41 frames -> 2 digits, 101 frames -> 3). ".ppm" is appended when the pattern has no
extension. PROJDUMP=1 keeps its old behaviour (frames 5 and 21 into /tmp); internally
both now share one DumpFrame() function in projgrph.C which picks the pixel source per
mode: the software framebuffer for -g and -L, XGetImage for the primitives path. Dumped
frames are bit-identical to the window contents, so md5 comparison across modes works.

Use "./proj -h" to get a short usage hint.

Enjoy!

