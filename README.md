# graphics-openGL
One interesting computer graphics project written in C++ using OpenGL library.

## Current state: version 4.6 (macOS)
The current version is `sphere-v4.6.cpp`. It runs on macOS with Apple's built-in GLUT and OpenGL, tested on macOS 27.2 (Apple M3 Pro). Apple deprecated OpenGL and GLUT years ago, but both still ship with macOS. The code keeps a freeglut path for Linux and Windows, which has not been tested since version 3.0.3.

What you see and hear
1. You are inside a large sphere lined with a picture (environment map), in purple fog.
2. 150 small square particles fall from the top of the world. The first load falls as one bunch from the north pole; after that they rain down from a cap around the pole that covers a quarter of the northern hemisphere. Each square shows, chosen at random when it appears, either the sphere's picture or `pic2.jpeg`, the same way round on both sides.
3. A torus floats up and down in the middle. Every 15 to 25 seconds it changes its look, in a loop: plain (as in the earlier versions), pine branches and bullfinches (W2), Christmas ornaments (W8), an emerald ribbon lattice with kissing boughs, Christmas trees, reindeer and Santa hats (G3b).
4. Music: `tuman-novogodnyaya-mashup.mp3`, a mash-up of `tuman.mp3` and `novogodnyaya.mp3`, looping.

Controls
1. WASD - moving the viewpoint
2. LMB + cursor - adjusting the angle view
3. F/G - increase/decrease fog density
4. Esc - quit

Known quirks: the animation advances once per frame, so it runs about twice as fast on a 120 Hz screen as on a 60 Hz one; the random numbers are not seeded, so every run repeats the same sequence.

## Build and run on macOS
You need the Xcode Command Line Tools (`xcode-select --install`). In the folder with the source, the pictures and the music:
```
clang -O2 -c miniaudio.c
clang++ -std=c++11 -O2 -DGL_SILENCE_DEPRECATION sphere-v4.6.cpp miniaudio.o -framework OpenGL -framework GLUT -o sphere
./sphere
```
Start `./sphere` from that folder: the program opens its pictures and music by file name.

## Make a macOS app
`./make-app.sh --zip` builds `app-build/Sphere.app` and `app-build/Sphere-4.6-macOS.zip`: one app for Apple silicon and Intel Macs, macOS 12 or later, signed, with its pictures, music and an icon inside. The script reads from the source which files the app needs. Useful options (`./make-app.sh --help` lists them all):
- `--replace NAME=FILE` puts another file into the app under a name the code uses, for example other music;
- `--assets DIR` takes the pictures and music from another folder first;
- `--icon IMAGE`, `--name`, `--bundle-id`, `--version` change the icon and the app's details (the bundle ID is still the placeholder `com.example.sphere`);
- `--identity "Developer ID Application: NAME (TEAMID)" --notarize PROFILE` signs and notarizes the app for distribution.

Without a Developer ID the app is signed ad hoc. It opens directly on the Mac that built it; on another Mac, a downloaded copy needs one approval in System Settings > Privacy & Security > Open Anyway.

## Files
- `sphere-v4.6.cpp`: the current version. `sphere-v4.0.cpp`, `sphere-v4.2.cpp` to `sphere-v4.5.cpp`: the steps before it (see the changes at the end).
- `make-app.sh`: builds the macOS app.
- `miniaudio.c`, `miniaudio.h`: audio library (miniaudio 0.11.26). `stb_image.h`: image loader.
- Pictures: `grob-tex-1024-inv-sph.jpg` (sphere, particles, app icon), `pic2.jpeg` (particles), `torus-tex-w2.png`, `torus-tex-w8.png`, `torus-tex.png` (torus).
- Music: `tuman-novogodnyaya-mashup.mp3` (played by versions 4.5 and 4.6), `tuman.mp3` (played by versions 4.0 to 4.4), `novogodnyaya.mp3`.
- `Sphere-v4.2-macOS.zip`: the app of version 4.2 (unsigned).
- `readme-v4.0.md`: the earlier readme, with the version 3.0.3 instructions, kept as it was.
- Version 3.0.x (Ubuntu): `sphere3.0.2.cpp`, `sphere3.0.3.cpp`, `irrKlang/`, `libIrrKlang.so`, `tuman.ogg`, `stb/`, `Soyfer-OpenGL-Task.7z`, `Soyfer-OpenGL-Task-3.0.3.7z`.

## Credits
- stb_image (public domain or MIT) and miniaudio (public domain or MIT No Attribution).
- `torus-tex-w2.png` and `torus-tex-w8.png`: "christmas pattern" by bm.iphone on Flickr, CC BY 2.0 (https://www.flickr.com/photos/28686305@N07/22999556676 and https://www.flickr.com/photos/28686305@N07/22404406703), each used as two copies side by side.
- `torus-tex.png` (G3b) was drawn for this project.
- irrKlang, used by version 3.0.x only, comes with its own licence.

## Version 3.0.3 (original, Ubuntu)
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

## Changes in this version (4.3 to 4.6, since 4.2)
- v4.3: the particles start from the inner surface of a cap around the north pole (a quarter of the northern hemisphere), spread evenly over it, instead of a small disc above the torus; MAX_PARTICLES raised to 150.
- v4.4: the first load of particles falls as one bunch from the pole again, as in v4.2; each particle shows the sphere's picture or pic2.jpeg, chosen 50/50 at every spawn.
- v4.5: the music is a mash-up of tuman.mp3 and novogodnyaya.mp3; the torus gains and loses a festive picture in random slots of about 20 seconds.
- v4.6: the torus cycles through four looks, about 20 seconds each: plain, W2, W8, G3b.
- Music: tuman-novogodnyaya-mashup.mp3 now has both tracks at the same loudness, a 36-second overlap from 1:25 of tuman.mp3 and a 41-second overlap back from novogodnyaya.mp3, in a loose 3-against-2 groove.
- make-app.sh: builds a signed macOS app (Apple silicon and Intel, macOS 12 or later) with the pictures, music and icon inside; files can be swapped with --replace or --assets.
- New files: sphere-v4.3.cpp to sphere-v4.6.cpp, make-app.sh, novogodnyaya.mp3, tuman-novogodnyaya-mashup.mp3, torus-tex.png, torus-tex-w2.png, torus-tex-w8.png, readme-v4.0.md; README.md rewritten.
