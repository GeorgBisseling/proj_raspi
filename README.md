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

Use "./proj -h" to get a short usage hint.

Enjoy!

