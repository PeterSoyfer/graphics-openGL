#define _USE_MATH_DEFINES       // Windows/MSVC: defines M_PI; must stay above every #include
#include <iostream>
#include <cmath>
#include <cstdlib>              // exit(), rand(), RAND_MAX
#ifdef __APPLE__
#include <GLUT/glut.h>          // macOS: Apple's built-in GLUT and OpenGL
#else
#include <GL/glut.h>            // Linux, Windows: freeglut
#endif
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "miniaudio.h"          // audio playback; the library itself is compiled from miniaudio.c

#ifndef ASSET_DIR
#define ASSET_DIR ""            // CMake passes the project folder; plain builds use the current directory
#endif

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F     // OpenGL 1.2; the gl.h of Windows stops at 1.1
#endif


static GLuint texture_sphere, texture_particle;   // texture names (IDs), set in init_sphere() and init_particles()
static GLuint texture_particle_grob;   // the sphere's picture loaded a second time for the particles (mipmaps, clamped edges)

static GLuint load_texture(const char *file, bool particle)  // loads one picture, returns the new texture's name
{
	GLuint texture;
	int w,h,nch;
	
	unsigned char *data = stbi_load(file, &w, &h, &nch, 4);   // 4: every image type becomes RGBA

	if(!data)
	{
		std::cout << "\nFailed to load texture " << file << ": " << stbi_failure_reason() << "\n" << std::endl;
		exit(1);
	}

	glGenTextures(1,&texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	if(particle)     // smaller copies (mipmaps), so that distant particles do not flicker; edges not wrapped around
	{
		gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, w, h, GL_RGBA, GL_UNSIGNED_BYTE, data);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	else             // the sphere: exactly as before
	{
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, (const GLvoid*)data);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	}
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	stbi_image_free(data);
	return texture;
}

static GLUquadric *sphere;

const GLfloat sphere_radius=20;

static void init_sphere()
{
	sphere = gluNewQuadric();
	//load_texture();
	texture_sphere = load_texture(ASSET_DIR "grob-tex-1024-inv-sph.jpg", false);
}

static void draw_sphere()
{
	glBindTexture(GL_TEXTURE_2D, texture_sphere);
	gluQuadricDrawStyle(sphere, GLU_FILL);
	gluQuadricTexture(sphere, GL_TRUE);
	gluSphere(sphere, sphere_radius, 48, 48);
}

#define MAX_PARTICLES 150

//const float flux_size = 2.5;
const float particle_size = 0.25;
const float lifetime = 8;

//const float xpos = 0;
//const float ypos = 10;
//const float zpos = 0;

const float cap_height = sphere_radius/4;   // source: the cap around the north pole, area 1/4
const float bunch_radius = 2.5;   // the first load starts as a bunch this wide around the pole (the source disk of v4.2)

const float vx = 0;
const float vy = -40;
const float vz = 0;

const float grav_x = 0;
const float grav_y = 0;
const float grav_z = 0;

static GLuint loop;

typedef struct
{
	float life;
	float fade;
	
	float x,y,z;
	float xi,yi,zi;
	float xg,yg,zg;
	GLuint texture;   // this particle's picture, chosen at random at its spawn
}
particles;

static particles particle[MAX_PARTICLES];

static void place_on_cap(particles &p)   // a random point on the inner surface of the cap, uniform by area
{
	float y = sphere_radius - cap_height*(float)rand()/RAND_MAX;   // uniform height = uniform area (Archimedes)
	float angle = ((float)rand()/RAND_MAX)*2*M_PI;
	float rho = sqrt(sphere_radius*sphere_radius - y*y);           // distance from the vertical axis
	p.x = rho*cos(angle);
	p.y = y;
	p.z = rho*sin(angle);
}

static void place_in_bunch(particles &p)   // the first load: one compact group at the pole that falls together, as in v4.2
{
	float angle = ((float)rand()/RAND_MAX)*2*M_PI;
	float radius = bunch_radius*(float)rand()/RAND_MAX;        // as in v4.2: uniform radius, so denser near the axis
	p.x = radius*cos(angle);
	p.y = sqrt(sphere_radius*sphere_radius - radius*radius);   // on the cap, at most 0.16 below the pole: a flat group
	p.z = radius*sin(angle);
}

static GLuint random_particle_texture()   // 50/50, drawn at every spawn: the sphere's picture or pic2
{
	return rand() < RAND_MAX/2 ? texture_particle_grob : texture_particle;
}

static void init_particles()
{
	texture_particle = load_texture(ASSET_DIR "pic2.jpeg", true);   // the particles' picture: JPEG, PNG, BMP, GIF etc.
	texture_particle_grob = load_texture(ASSET_DIR "grob-tex-1024-inv-sph.jpg", true);   // the sphere's picture again, with the particle settings
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	
	glMatrixMode(GL_MODELVIEW);
	
	for (loop = 0; loop < MAX_PARTICLES; loop++)
	{
		particle[loop].life = (float)rand()/RAND_MAX;
		particle[loop].fade = 0.005;
		
		//float angle = ((float)rand()/RAND_MAX)*2*M_PI;
		//float radius = flux_size*(float)rand()/RAND_MAX;

		particle[loop].xi = vx;
		particle[loop].yi = vy;
		particle[loop].zi = vz;
		
		particle[loop].xg = grav_x;
		particle[loop].yg = grav_y;
		particle[loop].zg = grav_z;

		/*
		particle[loop].x = xpos+radius*cos(angle);
		particle[loop].y = ypos;
		particle[loop].z = zpos+radius*sin(angle);
		*/
		//place_on_cap(particle[loop]);
		place_in_bunch(particle[loop]);   // the first load falls in one bunch from the pole, as in v4.2
		particle[loop].texture = random_particle_texture();   // 50/50: the sphere's picture or pic2
	}
}

static void draw_particles()
{
	float slowdown=4e-4;

	glPushMatrix();
	//glDisable(GL_TEXTURE_2D);
	
	//glBindTexture(GL_TEXTURE_2D, texture_particle);   // v4.3: one picture for all particles; now bound per particle below
	glEnable(GL_CULL_FACE);                           // each side of a particle shows only the quad drawn for it
	glEnable(GL_ALPHA_TEST);                          // transparent pixels (PNG, GIF, TGA) are not drawn
	glAlphaFunc(GL_GREATER, 0.5);
	
	for (loop = 0; loop < MAX_PARTICLES; loop++)
	{
		float x = particle[loop].x;
		float y = particle[loop].y;
		float z = particle[loop].z;
		
		glBindTexture(GL_TEXTURE_2D, particle[loop].texture);   // this particle's picture (not allowed between glBegin and glEnd)
		glBegin(GL_QUADS);
		// front side, seen from +z (the starting view): the picture upright
		glTexCoord2d(0,1); glVertex3f(x-particle_size,y-particle_size,z);
		glTexCoord2d(1,1); glVertex3f(x+particle_size,y-particle_size,z);
		glTexCoord2d(1,0); glVertex3f(x+particle_size,y+particle_size,z);
		glTexCoord2d(0,0); glVertex3f(x-particle_size,y+particle_size,z);
		// back side, seen from -z: the same picture, upright and not mirrored
		glTexCoord2d(0,1); glVertex3f(x+particle_size,y-particle_size,z);
		glTexCoord2d(1,1); glVertex3f(x-particle_size,y-particle_size,z);
		glTexCoord2d(1,0); glVertex3f(x-particle_size,y+particle_size,z);
		glTexCoord2d(0,0); glVertex3f(x+particle_size,y+particle_size,z);
		glEnd();
		
		particle[loop].x += particle[loop].xi*slowdown;
		particle[loop].y += particle[loop].yi*slowdown;
		particle[loop].z += particle[loop].zi*slowdown;
		
		particle[loop].xi += particle[loop].xg;
		particle[loop].yi += particle[loop].yg;
		particle[loop].zi += particle[loop].zg;
		
		particle[loop].life -= particle[loop].fade*(1/lifetime);
		
		if (particle[loop].life < 0)
		{
			//float angle = ((float)rand()/RAND_MAX)*2*M_PI;
			//float radius = flux_size*(float)rand()/RAND_MAX;
			
			particle[loop].life = (float)rand()/RAND_MAX;
			particle[loop].fade = 0.005;

			/*
			particle[loop].x = xpos+radius*cos(angle);
			particle[loop].y = ypos;
			particle[loop].z = zpos+radius*sin(angle);

			particle[loop].xi = vx;
			particle[loop].yi = vy;
			particle[loop].zi = vz;
			*/
			
			place_on_cap(particle[loop]);
			particle[loop].texture = random_particle_texture();   // a new 50/50 picture at every spawn
		}
	}
	
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_CULL_FACE);   // the sphere is seen from inside: culling must stay off for it
	
	glPopMatrix();
	//glEnable(GL_TEXTURE_2D);
}

#define TORUS_MAJOR 1.5
#define TORUS_MINOR 0.8
#define TORUS_MAJOR_RES 32
#define TORUS_MINOR_RES 32
#define FOUNTAIN_HEIGHT 3.f

static GLfloat oscill=0, move=0.1, amplitude=3;

static GLuint torus_textures[3];                // the torus' pictures: W2, W8, G3b
static int torus_state = 0;                     // 0: no picture (as before), then W2, W8, G3b, and round again
static int torus_switch_ms = 0;                 // when it next gains or loses the picture (ms since start)

static void init_torus()
{
	const char *files[3] = {
		ASSET_DIR "torus-tex-w2.png",   // W2: "christmas pattern" by bm.iphone, Flickr, CC BY 2.0, two copies side by side:
		                                //     https://www.flickr.com/photos/28686305@N07/22999556676
		ASSET_DIR "torus-tex-w8.png",   // W8: "christmas pattern" by bm.iphone, Flickr, CC BY 2.0, two copies side by side:
		                                //     https://www.flickr.com/photos/28686305@N07/22404406703
		ASSET_DIR "torus-tex.png" };    // G3b: emerald ribbon lattice with decorations, drawn for this project
	for (int n = 0; n < 3; n++)
	{
		torus_textures[n] = load_texture(files[n], true);           // mipmaps, as for the particles, but...
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);   // ...repeating: each picture wraps around
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);   // the ring and the tube without a seam
	}
}

static int torus_slot_ms()                      // one quasi-periodic slot: 15 to 25 s, about 20 s on average
{
	return 15000 + rand() % 10001;
}

static GLuint build_torus_list(bool textured)   // the torus geometry (as before), with or without texture coordinates
{
	GLuint list = glGenLists(1);
	int i, j, k;
	double s, t, x, y, z, nx, ny, nz, scale, twopi;

	glNewList(list, GL_COMPILE);
	twopi = 2.0 * M_PI;
	for (i = 0;  i < TORUS_MINOR_RES;  i++)
	{
		glBegin(GL_QUAD_STRIP);
		for (j = 0;  j <= TORUS_MAJOR_RES;  j++)
		{
			for (k = 1;  k >= 0;  k--)
			{
				s = (i + k) % TORUS_MINOR_RES + 0.5;
				t = j % TORUS_MAJOR_RES;
				x = (TORUS_MAJOR + TORUS_MINOR * cos(s * twopi / TORUS_MINOR_RES)) * cos(t * twopi / TORUS_MAJOR_RES);
				z = FOUNTAIN_HEIGHT + TORUS_MINOR * sin(s * twopi / TORUS_MINOR_RES);
				y = (TORUS_MAJOR + TORUS_MINOR * cos(s * twopi / TORUS_MINOR_RES)) * sin(t * twopi / TORUS_MAJOR_RES);
				nx = x - TORUS_MAJOR * cos(t * twopi / TORUS_MAJOR_RES);
				ny = y;
				nz = z - TORUS_MAJOR * sin(t * twopi / TORUS_MAJOR_RES);
				scale = 1.0 / sqrt(nx*nx + ny*ny + nz*nz);
				nx *= scale;
				ny *= scale;
				nz *= scale;
				if (textured)   // once around the ring (not mirrored) and the tube, the picture's middle row facing the viewer
					glTexCoord2d(-(double)j / TORUS_MAJOR_RES, (i + k + 0.5) / TORUS_MINOR_RES + 0.25);
				glNormal3f((float) nx, (float) ny, (float) nz);
				glVertex3f((float) x, (float) y, (float) z);
			}
		}
		glEnd();
	}
	glEndList();
	return list;
}

static void draw_torus(void)
{
	static GLuint plain_list = 0, textured_list = 0;
	if (!plain_list)
	{
		plain_list = build_torus_list(false);
		textured_list = build_torus_list(true);
	}

	int now = glutGet(GLUT_ELAPSED_TIME);       // gain or lose the picture at the end of each random slot
	if (torus_switch_ms == 0)
		torus_switch_ms = now + torus_slot_ms();
	else if (now >= torus_switch_ms)
	{
		torus_state = (torus_state + 1) % 4;   // no picture -> W2 -> W8 -> G3b -> no picture ...
		torus_switch_ms = now + torus_slot_ms();
	}

	glTranslatef(0,amplitude*sin(oscill),0);

	if (torus_state > 0)
	{
		glBindTexture(GL_TEXTURE_2D, torus_textures[torus_state - 1]);
		glCallList(textured_list);
	}
	else
	{
		glBindTexture(GL_TEXTURE_2D, texture_sphere);     // the torus has no texture coordinates of its own: it takes
		glTexCoord2d(0,0);                                // the colour at corner (0,0) of the sphere image, as before
		glCallList(plain_list);
	}
}

const GLfloat fogColor[4]= {0.5, 0, 0.5, 1}; //purple haze

static GLfloat fog_density=0.06;

static void render_fog()
{
	glFogi(GL_FOG_MODE,GL_EXP2); //LINEAR,EXP,EXP2
	glFogfv(GL_FOG_COLOR, fogColor);
	glFogf(GL_FOG_DENSITY, fog_density);
	glFogf(GL_FOG_START, 0);
	glFogf(GL_FOG_END, 5);
	glHint(GL_FOG_HINT, GL_NICEST);
}

static GLfloat camx = 0, camy = 11, camz = 15.5;
static GLfloat viewx = 0, viewy = -0.6, viewz = -0.8;

void display()
{
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	
	gluLookAt(camx, camy, camz, camx+viewx, camy+viewy, camz+viewz, 0, 1, 0);
	
	glEnable(GL_DEPTH_TEST);

	draw_sphere();

	draw_particles();
	
	draw_torus();

	glutPostRedisplay();

	render_fog();
	
	glDisable(GL_DEPTH_TEST);
	
	glFlush();
	glutSwapBuffers();
}

const GLfloat fraction = 0.15;

void movecam(GLfloat fwd, GLfloat strafe)
{
	GLfloat spd = 1/sqrt(viewx * viewx + viewy * viewy + viewz * viewz);

	camx += (viewx * fwd - viewz * strafe) * spd;
	camy += (viewy * fwd) * spd;
	camz += (viewz * fwd + viewx * strafe) * spd;
}

int mousex = -0x10000, mousey;

void mouse(int button, int state, int x, int y)
{
  mousex = -0x10000;
  if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
  {
    mousex = x;
    mousey = y;
  }
}

void rotate2d(GLfloat ang, GLfloat& x, GLfloat& y)
{
  double cos_a = cos(ang), sin_a = sin(ang);
  double xr = x * cos_a - y * sin_a;
  double yr = x * sin_a + y * cos_a;
  x = xr;
  y = yr;
}

void motion(int x, int y)
{
  if (mousex != -0x10000)
  {
    GLfloat mdx = (x - mousex) * -0.01;
    GLfloat mdy = (y - mousey) * -0.01;
    GLfloat xang = atan2(viewx, viewz);
    rotate2d(xang, viewx, viewz);
    rotate2d(mdy, viewz, viewy);
    rotate2d(-xang - mdx, viewx, viewz);
  }
  mousex = x;
  mousey = y;
}

void keyboard(unsigned char key, int xx, int yy)
{
	switch(key)
	{
		case 27: glutDestroyWindow(glutGetWindow()); exit(0); break;
    case 'w':
    	if(camx*camx+camy*camy+camz*camz<0.95*sphere_radius*sphere_radius)
    		movecam(fraction,0);
    	else camx=camy=camz=0;
    	break;
    case 's':
    	if(camx*camx+camy*camy+camz*camz<0.95*sphere_radius*sphere_radius)
    		movecam(-fraction,0);
    	else camx=camy=camz=0;
    	break;
    case 'a':
    	if(camx*camx+camy*camy+camz*camz<0.95*sphere_radius*sphere_radius)
    		movecam(0,-fraction);
    	else camx=camy=camz=0;
    	break;
    case 'd':
    	if(camx*camx+camy*camy+camz*camz<0.95*sphere_radius*sphere_radius)
    		movecam(0,fraction);
    	else camx=camy=camz=0;
    	break;
    case 'f': if(fog_density<=0.06) fog_density+=0.04; break;
		case 'g': if(fog_density>=0.04) fog_density-=0.04; break;
	}
}

static void idle()
{
	if(oscill < 360) oscill+=move;
	else oscill=0;
	glutPostRedisplay();
}

void reshape(int w, int h)
{
	if (h == 0) h = 1;

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();

	glViewport(0, 0, w, h);
	gluPerspective(45, (float)w/h, 1, 1000);
}

void init()
{
	glClearColor(0.6,0,0.6,0); //deep purple
	glClearDepth(1.0f);
	
	static ma_engine audio;                  // background music (miniaudio)
	static ma_sound  music;
	if (ma_engine_init(NULL, &audio) == MA_SUCCESS &&
	    //ma_sound_init_from_file(&audio, ASSET_DIR "tuman.mp3", MA_SOUND_FLAG_STREAM, NULL, NULL, &music) == MA_SUCCESS)
	    ma_sound_init_from_file(&audio, ASSET_DIR "tuman-novogodnyaya-mashup.mp3", MA_SOUND_FLAG_STREAM, NULL, NULL, &music) == MA_SUCCESS)
	{
		ma_sound_set_looping(&music, MA_TRUE);
		ma_sound_start(&music);
	}
	else
		//std::cerr << "Sound disabled: no audio device, or tuman.mp3 not found" << std::endl;
		std::cerr << "Sound disabled: no audio device, or tuman-novogodnyaya-mashup.mp3 not found" << std::endl;
	
	init_sphere();
	
	init_particles();
	init_torus();

	glEnable(GL_TEXTURE_2D);
	
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);
	
	glEnable(GL_FOG);
}

#define WIN_W 800
#define WIN_H 600

int main(int argc, char** argv)
{
	glutInit(&argc, argv);
	
	glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
	glutInitWindowSize(WIN_W, WIN_H);
	glutInitWindowPosition(100, 100);
	
	glutCreateWindow("");

	init();

	glutDisplayFunc(display);

	glutReshapeFunc(reshape);	
	glutKeyboardFunc(keyboard);
	glutMouseFunc(mouse);
	glutMotionFunc(motion);
	
	glutIdleFunc(idle);
	
	glutMainLoop();
	exit(EXIT_SUCCESS);
}
