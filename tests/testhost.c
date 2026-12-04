// Host FFGL mínimo (Linux, EGL headless) para testar o GenerativeArena fora do Resolume.
// Simula vários frames com áudio sintético (FFT) e beat info a 120 BPM.
//
// Uso: testhost <plugin.so> <W> <H> <segundos> <audio> <out.rgba> [idx=valor ...]
//   audio: 0 = silêncio, 1 = kick+hats+baixo (drop), 2 = só pad calmo (breakdown),
//          3 = sequência drop (0-8 s) -> breakdown (8-16 s) -> drop
// VERBOSE=1 lista os parâmetros; LOG=1 imprime o estado do áudio por frame.
#include <GL/glew.h>
#include <EGL/egl.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>

typedef union { uint32_t UIntValue; void* PointerValue; } FFMixed;
typedef FFMixed ( *PlugMain )( uint32_t, FFMixed, void* );
typedef struct { uint32_t ParameterNumber; FFMixed NewParameterValue; } SetParameterStruct;
typedef struct { uint32_t ParameterNumber, ElementNumber; FFMixed NewParameterValue; } SetElemStruct;
typedef struct { float bpm, barPhase; } BeatInfo;
typedef struct { char* address; uint32_t maxToWrite; } StrBuf;
typedef struct { uint32_t parameterNumber; StrBuf sb; } GetStr;
typedef struct { GLuint x, y, width, height; } Viewport;
typedef struct { uint32_t numInputTextures; void** inputTextures; GLuint HostFBO; } ProcGL;

static double now( void )
{
	struct timespec ts;
	clock_gettime( CLOCK_MONOTONIC, &ts );
	return ts.tv_sec + ts.tv_nsec * 1e-9;
}

int main( int argc, char** argv )
{
	if( argc < 7 ) { fprintf( stderr, "args\n" ); return 1; }
	int W = atoi( argv[ 2 ] ), H = atoi( argv[ 3 ] );
	double secs = atof( argv[ 4 ] );
	int audioMode = atoi( argv[ 5 ] );

	EGLDisplay dpy = eglGetDisplay( EGL_DEFAULT_DISPLAY );
	eglInitialize( dpy, NULL, NULL );
	EGLint ca[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_NONE };
	EGLConfig cfg; EGLint n;
	eglChooseConfig( dpy, ca, &cfg, 1, &n );
	eglBindAPI( EGL_OPENGL_API );
	EGLint cta[] = { EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 1,
	                 EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE };
	EGLContext ctx = eglCreateContext( dpy, cfg, EGL_NO_CONTEXT, cta );
	if( !ctx || !eglMakeCurrent( dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx ) ) { fprintf( stderr, "no ctx\n" ); return 1; }
	glewExperimental = GL_TRUE;
	glewInit();
	glGetError();

	void* lib = dlopen( argv[ 1 ], RTLD_NOW );
	if( !lib ) { fprintf( stderr, "%s\n", dlerror() ); return 1; }
	PlugMain pm = (PlugMain)dlsym( lib, "plugMain" );
	FFMixed z = { 0 };
	pm( 34, z, NULL );

	GLuint tout, fbo;
	glGenTextures( 1, &tout ); glBindTexture( GL_TEXTURE_2D, tout );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL );
	glBindTexture( GL_TEXTURE_2D, 0 );
	glGenFramebuffers( 1, &fbo ); glBindFramebuffer( GL_FRAMEBUFFER, fbo );
	glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tout, 0 );
	glViewport( 0, 0, W, H );

	Viewport vp = { 0, 0, (GLuint)W, (GLuint)H };
	FFMixed a; a.PointerValue = &vp;
	void* inst = pm( 18, a, NULL ).PointerValue;
	if( !inst || inst == (void*)(uintptr_t)0xFFFFFFFF ) { fprintf( stderr, "instantiate falhou (shader?)\n" ); return 2; }

	uint32_t np = pm( 4, z, NULL ).UIntValue;
	int fftIdx = -1;
	for( uint32_t i = 0; i < np; i++ )
	{
		FFMixed ai; ai.UIntValue = i;
		uint32_t type = pm( 15, ai, NULL ).UIntValue; // GET_PARAMETER_TYPE
		if( type == 12 /*FF_TYPE_BUFFER*/ ) fftIdx = (int)i;
		if( getenv( "VERBOSE" ) )
		{
			char dn[ 64 ] = { 0 };
			GetStr g1 = { i, { dn, 63 } };
			FFMixed a2; a2.PointerValue = &g1;
			const char* nm = (const char*)pm( 5, ai, NULL ).PointerValue;
			pm( 51, a2, inst );
			printf( "%2u %-14.16s | %-24s | type %u\n", i, nm, dn, type );
		}
	}
	FFMixed sr; sr.UIntValue = 48000;
	pm( 40, sr, inst );

	for( int k = 7; k < argc; k++ )
	{
		unsigned idx; float v;
		if( sscanf( argv[ k ], "%u=%f", &idx, &v ) == 2 )
		{
			SetParameterStruct sp; sp.ParameterNumber = idx; memcpy( &sp.NewParameterValue.UIntValue, &v, 4 );
			FFMixed b; b.PointerValue = &sp;
			pm( 8, b, inst );
		}
	}

	const int N = 1024; // tem de coincidir com ParamFFT::Create( "FFT", 1024 )
	const float binHz = 24000.0f / N;
	double t0 = now(), t = 0;
	int frames = 0;
	srand( 1 );
	while( t < secs )
	{
		t = now() - t0;
		// beat info a 120 BPM
		BeatInfo bi = { 120.0f, (float)fmod( t / 2.0, 1.0 ) };
		FFMixed bb; bb.PointerValue = &bi;
		pm( 38, bb, inst );

		// FFT sintético
		double beat = fmod( t * 2.0, 1.0 );           // fase da batida (120 BPM)
		double off  = fmod( t * 2.0 + 0.5, 1.0 );     // contratempo
		int mode = audioMode;
		if( audioMode == 3 ) mode = ( t > 8.0 && t < 16.0 ) ? 2 : 1; // drop -> breakdown -> drop
		for( int i = 0; i < N && fftIdx >= 0; i++ )
		{
			float f = i * binHz, m = 0.0005f * (float)rand() / RAND_MAX;
			if( mode == 1 )
			{
				m += 0.35f * expf( -(float)beat * 9.0f ) * expf( -powf( ( f - 60.0f ) / 40.0f, 2.0f ) );   // kick
				m += 0.10f * expf( -powf( ( f - 110.0f ) / 30.0f, 2.0f ) );                               // baixo
				m += 0.05f * expf( -powf( ( f - 800.0f ) / 400.0f, 2.0f ) ) * ( 0.7f + 0.3f * sinf( t * 3 ) ); // médios
				if( f > 6000 && f < 14000 ) m += 0.04f * expf( -(float)off * 25.0f );                         // hats
			}
			else if( mode == 2 )
				m += 0.02f * expf( -powf( ( f - 400.0f ) / 300.0f, 2.0f ) ) * ( 0.8f + 0.2f * sinf( t ) );   // pad calmo
			SetElemStruct se = { (uint32_t)fftIdx, (uint32_t)i };
			memcpy( &se.NewParameterValue.UIntValue, &m, 4 );
			FFMixed e; e.PointerValue = &se;
			pm( 37, e, inst );
		}

		ProcGL pg = { 0, NULL, fbo };
		FFMixed c; c.PointerValue = &pg;
		if( pm( 17, c, inst ).UIntValue != 0 ) { fprintf( stderr, "process falhou\n" ); return 3; }
		frames++;
		// FRAME_DIR=pasta: grava um frame a cada 1/15 s (para GIFs de demonstração)
		static double nextDump = 0.0;
		static int dumpN = 0;
		const char* fd = getenv( "FRAME_DIR" );
		if( fd && t >= nextDump )
		{
			nextDump += 1.0 / 15.0;
			unsigned char* buf = malloc( W * H * 4 );
			glReadPixels( 0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, buf );
			char path[ 512 ];
			snprintf( path, sizeof path, "%s/%04d.rgba", fd, dumpN++ );
			FILE* ff = fopen( path, "wb" ); fwrite( buf, 1, W * H * 4, ff ); fclose( ff );
			free( buf );
		}
		usleep( 8000 );
	}
	glFinish();
	GLenum e = glGetError();
	if( e ) fprintf( stderr, "GL error 0x%x\n", e );
	unsigned char* out = malloc( W * H * 4 );
	glReadPixels( 0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, out );
	FILE* f = fopen( argv[ 6 ], "wb" ); fwrite( out, 1, W * H * 4, f ); fclose( f );
	if( getenv( "LOG" ) ) fprintf( stderr, "frames=%d fps=%.1f\n", frames, frames / t );
	pm( 19, z, inst );
	return 0;
}
