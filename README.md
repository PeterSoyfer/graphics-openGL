# graphics-openGL
One interesting computer graphics project written in C++ using OpenGL library.

Version 4.2 (macOS)
irrKlang replaced by miniaudio (music: tuman.mp3); runs on macOS with Apple's GLUT;
particles show their own picture (pic2.jpeg), the same on both sides.
1. Keep sphere-v4.2.cpp, stb_image.h, miniaudio.h, miniaudio.c,
   grob-tex-1024-inv-sph.jpg, pic2.jpeg and tuman.mp3 in one folder.
2. Execute in Terminal: "clang -O2 -c miniaudio.c"
3. Then: "clang++ -std=c++11 -O2 -DGL_SILENCE_DEPRECATION sphere-v4.2.cpp miniaudio.o
   -framework OpenGL -framework GLUT -o sphere"
4. Run ./sphere from that folder (Esc quits), and enjoy!
Tested on macOS 27.2 (Apple M3 Pro).

Compilation instructions
1. Download and extract the file 'Soyfer-OpenGL-Task-3.0.3.7z'
2. libIrrKlang.so must be placed in the compiler directory (e.g. /user/lib/x86_64-linux-gnu).
   I recommend simply copying and pasting this library under Root permissions.
3. Execute the following command in Terminal: "g++ sphere3.0.3.cpp -lglut -lGLU -lGL -lIrrKlang"
4. Then open 'a.out' file and enjoy!

System configuration
1. OS: Ubuntu 18.04.4 LTS (Bionic Beaver); also successfully tested on Debian GNU/Linux 12 (BookWorm)
2. CPU: Intel Core i3-8145U 2.10 GHz
3. RAM: 2 GB
4. GPU: Intel UHD Graphics 620
5. Programming language: C/C++

Graphical effects
1. First-order particles' system
2. Object animation
3. Environmental maps
4. Fog
5. Program-defined non-trvially shaped object (torus)
6. User can move his/hers viewpoint
7. Music theme

Controls
1. WASD - moving the viewpoint
2. LMB + cursor - adjusting the angle view
3. F/G - increase/decrease fog density

Libraries used: iostream, cmath, GL/glut.h, stb_image.h, irrKlang/irrKlang.h
