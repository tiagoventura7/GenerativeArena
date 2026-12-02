// GenerativeArena — source FFGL para Resolume (Windows e macOS)
// Fundos generativos em tempo real (39 motores, 14 paletas + personalizada, blend,
// simetria, autopilot, surprise) que reagem às frequências e à dinâmica do áudio.
#include <FFGLSDK.h>
#include <random>
#include <set>
#include <string>
#include <vector>
#ifdef __linux__
#include <cstdio>
#include <cstdlib>
#endif
#include "AudioAnalyzer.h"
#include "GenerativeShader.h"

using namespace ffglqs;

static const std::vector< const char* > kEngines = {
	// Organic
	"Mist", "Aurora", "Liquid", "Nebula", "Lava", "Silk", "Ocean",
	// Geometric
	"Tunnel", "Hex Grid", "Rings", "Polygons", "Triangles", "Starburst", "Truchet",
	// Light & Stage
	"Beams", "Lasers", "Strobe Bars", "Scanner", "Spotlights", "Outlines",
	// Patterns
	"Checker Warp", "Stripes", "Dots", "Moire", "Plasma", "Voronoi",
	// Gradients
	"Linear Sweep", "Radial Glow", "Conic", "Gradient Blobs",
	// 3D
	"Synth Grid", "Orbs", "Cube Field", "Warp Speed",
	// Audio
	"Spectrum Bars", "Spectrum Ring", "Spectrum Waves", "Pulse Line", "LED VU",
};
static const char* kGroups[] = { "Organic", "Geometric", "Light", "Pattern", "Gradient", "3D", "Audio" };
static const int kGroupStart[] = { 0, 7, 14, 20, 26, 30, 34, 39 };

static const std::vector< const char* > kPalettes = {
	"Neon", "Sunset", "Ocean", "Fire", "Ice", "Forest", "Candy", "Gold",
	"Cyber", "Vapor", "Mono", "Rainbow", "Lava", "Worship", "Custom",
};

class GenerativeArena : public Source
{
public:
	GenerativeArena() :
		rng( std::random_device{}() )
	{
		// --- Engine
		std::vector< ParamOption::Option > eng, blendEng, pal;
		for( size_t i = 0; i < kEngines.size(); ++i )
		{
			std::string nm = std::string( groupOf( (int)i ) ) + " - " + kEngines[ i ];
			eng.push_back( { nm, (float)i } );
		}
		blendEng.push_back( { "None", 0.0f } );
		for( auto& o : eng ) blendEng.push_back( o );
		for( auto p : kPalettes ) pal.push_back( { p } );

		Add( ParamOption::Create( "Engine", eng, 0 ), "Engine", "Engine" );
		Add( ParamOption::Create( "Palette", pal, 0 ), "Palette", "Engine" );
		Add( ParamRange::Create( "Speed", 1.0f, { 0.0f, 3.0f } ), "Speed", "Engine" );
		Add( ParamRange::Create( "Scale", 1.0f, { 0.25f, 4.0f } ), "Scale", "Engine" );
		Add( ParamRange::Create( "Detail", 0.5f, { 0.0f, 1.0f } ), "Detail", "Engine" );
		Add( ParamRange::CreateInteger( "Variation", 0, { 0, 999 } ), "Variation", "Engine" );
		Add( ParamRange::Create( "Rotate", 0.0f, { -1.0f, 1.0f } ), "Rotate", "Engine" );

		// --- Blend
		Add( ParamOption::Create( "BlendEngine", blendEng, 0 ), "Blend Engine", "Blend" );
		Add( ParamOption::Create( "BlendMode", { { "Mix" }, { "Add" }, { "Screen" }, { "Multiply" }, { "Difference" }, { "Mask" } }, 2 ), "Blend Mode", "Blend" );
		Add( ParamRange::Create( "BlendAmt", 0.5f, { 0.0f, 1.0f } ), "Blend Amount", "Blend" );

		// --- Symmetry
		Add( ParamOption::Create( "Symmetry", { { "Off" }, { "Mirror H" }, { "Mirror V" }, { "Quad" }, { "Kaleido" } }, 0 ), "Symmetry", "Symmetry" );
		Add( ParamRange::CreateInteger( "Slices", 6, { 2, 24 } ), "Kaleido Slices", "Symmetry" );

		// --- Color
		Add( ParamRange::Create( "PalShift", 0.0f, { 0.0f, 1.0f } ), "Palette Shift", "Color" );
		Add( ParamRange::Create( "PalCycle", 0.0f, { 0.0f, 1.0f } ), "Palette Cycle", "Color" );
		Add( ParamRange::Create( "Brightness", 1.0f, { 0.0f, 2.0f } ), "Brightness", "Color" );
		Add( ParamRange::Create( "Contrast", 1.0f, { 0.0f, 2.0f } ), "Contrast", "Color" );
		Add( ParamRange::Create( "Saturation", 1.0f, { 0.0f, 2.0f } ), "Saturation", "Color" );
		Add( ParamRange::Create( "Vignette", 0.3f, { 0.0f, 1.0f } ), "Vignette", "Color" );
		AddColor( "CustomA", "Custom Color 1", 0.92f );
		AddColor( "CustomB", "Custom Color 2", 0.55f );
		AddColor( "CustomC", "Custom Color 3", 0.12f );

		// --- Audio
		fftParam = ParamFFT::Create( "FFT", 1024 );
		AddParam( fftParam );
		SetParamGroup( (unsigned)params.size() - 1, "Audio" );
		Add( ParamRange::Create( "React", 0.7f, { 0.0f, 1.0f } ), "Audio Reactivity", "Audio" );
		Add( ParamRange::Create( "Gain", 1.0f, { 0.0f, 8.0f } ), "Input Gain", "Audio" );
		Add( ParamBool::Create( "AutoGain", true ), "Auto Gain", "Audio" );
		Add( ParamRange::Create( "Smooth", 0.4f, { 0.0f, 1.0f } ), "Smoothing", "Audio" );
		Add( ParamRange::Create( "Sensitivity", 0.5f, { 0.0f, 1.0f } ), "Beat Sensitivity", "Audio" );
		Add( ParamRange::Create( "EngReact", 0.7f, { 0.0f, 1.0f } ), "Engine Reaction", "Audio" );
		Add( ParamRange::Create( "BassZoom", 0.4f, { 0.0f, 1.0f } ), "Bass > Zoom", "Audio" );
		Add( ParamRange::Create( "MidSpeed", 0.3f, { 0.0f, 1.0f } ), "Mid > Speed", "Audio" );
		Add( ParamRange::Create( "HighDetail", 0.3f, { 0.0f, 1.0f } ), "High > Detail", "Audio" );
		Add( ParamRange::Create( "LevelBright", 0.4f, { 0.0f, 1.0f } ), "Level > Brightness", "Audio" );
		Add( ParamRange::Create( "KickFlash", 0.15f, { 0.0f, 1.0f } ), "Kick > Flash", "Audio" );
		Add( ParamRange::Create( "KickColor", 0.0f, { 0.0f, 1.0f } ), "Kick > Color Jump", "Audio" );
		Add( ParamRange::Create( "ToneColor", 0.0f, { 0.0f, 1.0f } ), "Tone > Color", "Audio" );
		Add( ParamRange::Create( "DynIntensity", 0.5f, { 0.0f, 1.0f } ), "Dynamics > Intensity", "Audio" );
		Add( ParamBool::Create( "Meter", false ), "Show Audio Meter", "Audio" );

		// --- Sync
		Add( ParamBool::Create( "TempoSync", false ), "Speed Follows BPM", "Sync" );
		Add( ParamRange::Create( "BeatPulse", 0.3f, { 0.0f, 1.0f } ), "Beat Pulse", "Sync" );
		Add( ParamOption::Create( "PulseSrc", { { "BPM" }, { "Kick (audio)" }, { "BPM + Kick" } }, 2 ), "Pulse Source", "Sync" );
		Add( ParamTrigger::Create( "Pulse" ), "Pulse", "Sync" );

		// --- Autopilot
		Add( ParamOption::Create( "Autopilot", { { "Off" }, { "4 bars" }, { "8 bars" }, { "16 bars" }, { "32 bars" }, { "On Drop (audio)" } }, 0 ), "Autopilot", "Autopilot" );
		Add( ParamOption::Create( "AutoScope", { { "Same group" }, { "All engines" } }, 1 ), "Autopilot Scope", "Autopilot" );
		Add( ParamRange::Create( "TransBeats", 2.0f, { 0.0f, 16.0f } ), "Transition (beats)", "Autopilot" );
		Add( ParamTrigger::Create( "Surprise" ), "Surprise", "Autopilot" );

		// --- Quality
		Add( ParamBool::Create( "AntiAlias", false ), "Anti-alias (4x)", "Quality" );

		SetFragmentShader( kGenerativeFragment );
	}

	const char* GetShortName() override
	{
		static const char* sname = "GenArena";
		return sname;
	}

	FFResult Init() override
	{
		GLuint prog = shader.GetGLID();
		locSpec     = glGetUniformLocation( prog, "aSpec" );
		locLE       = glGetUniformLocation( prog, "uLE" );
		locLP       = glGetUniformLocation( prog, "uLP" );
		locLS       = glGetUniformLocation( prog, "uLS" );
		return FF_SUCCESS;
	}

	void Update() override
	{
		const float dt = std::clamp( deltaTime, 0.0f, 0.1f );

		// ---------------------------------------------------------- tempo musical
		float curBpm = bpm > 1.0f ? bpm : 120.0f;
		float bp     = barPhase;
		if( bp != lastBarPhase ) barPhaseStill = 0.0f;
		else barPhaseStill += dt;
		if( barPhaseStill > 1.0f ) // o host não envia beat info: relógio interno
		{
			internalBar = std::fmod( internalBar + dt * curBpm / 240.0f, 1.0f );
			bp          = internalBar;
		}
		bool newBar = bp < prevBp - 0.5f;
		prevBp      = bp;
		lastBarPhase = barPhase;
		float beatPhase = std::fmod( bp * 4.0f, 1.0f );
		float beatSec   = 60.0f / curBpm;

		// ---------------------------------------------------------- áudio
		AudioAnalyzer::Settings as;
		as.gain        = Val( "Gain" );
		as.autoGain    = Val( "AutoGain" ) > 0.5f;
		as.smoothing   = Val( "Smooth" );
		as.sensitivity = Val( "Sensitivity" );
		audio.Process( fftParam->fftData, (float)( sampleRate > 0 ? sampleRate : 44100 ), dt, as );
		const float R = Val( "React" );
#ifdef __linux__ // só para os testes headless
		if( getenv( "GA_DEBUG" ) && ( audio.kickOnset || audio.snareOnset || audio.hatOnset || audio.drop || ( dbgT += dt ) > 0.5f ) )
		{
			dbgT = 0.0f;
			fprintf( stderr, "t=%6.2f bar=%.2f B=%.2f M=%.2f H=%.2f L=%.2f dyn=%.2f tone=%.2f %s%s%s%s\n", timeNow, bp, audio.bass, audio.mid, audio.high,
			         audio.level, audio.dyn, audio.tone, audio.kickOnset ? "KICK " : "", audio.snareOnset ? "SNARE " : "", audio.hatOnset ? "HAT " : "", audio.drop ? "DROP" : "" );
		}
#endif

		// ---------------------------------------------------------- escolhas do utilizador
		int pEng = (int)Val( "Engine" ), pPal = (int)Val( "Palette" ), pVar = (int)Val( "Variation" );
		int pBlend = (int)Val( "BlendEngine" ) - 1, pSym = (int)Val( "Symmetry" ), pSlices = (int)Val( "Slices" );
		if( first )
		{
			curEng = pEng; curPal = pPal; curSeed = (float)pVar; blendEng = pBlend; sym = pSym; slices = pSlices;
			prevEng = curEng; prevPal = curPal; prevSeed = curSeed;
			fade = 1.0f;
			first = false;
		}
		float transSec = Val( "TransBeats" ) * beatSec;
		if( pEng != lastP[ 0 ] || pPal != lastP[ 1 ] || pVar != lastP[ 2 ] ) StartTransition( pEng, pPal, (float)pVar, transSec );
		if( pBlend != lastP[ 3 ] ) blendEng = pBlend;
		if( pSym != lastP[ 4 ] ) sym = pSym;
		if( pSlices != lastP[ 5 ] ) slices = pSlices;
		lastP[ 0 ] = pEng; lastP[ 1 ] = pPal; lastP[ 2 ] = pVar; lastP[ 3 ] = pBlend; lastP[ 4 ] = pSym; lastP[ 5 ] = pSlices;

		// ---------------------------------------------------------- surprise / autopilot
		if( Val( "Surprise" ) > 0.5f ) Surprise( transSec, false );
		int ap = (int)Val( "Autopilot" );
		if( newBar ) ++barCount;
		if( ap >= 1 && ap <= 4 )
		{
			int every = 4 << ( ap - 1 );
			if( newBar && barCount % every == 0 ) Surprise( transSec, Val( "AutoScope" ) < 0.5f );
		}
		else if( ap == 5 && audio.drop )
			Surprise( std::min( transSec, 0.25f ), Val( "AutoScope" ) < 0.5f );

		if( fade < 1.0f ) fade = fadeDur > 0.0f ? std::min( 1.0f, fade + dt / fadeDur ) : 1.0f;

		// ---------------------------------------------------------- pulso / sync
		int src = (int)Val( "PulseSrc" );
		float bpmPulse = std::exp( -beatPhase * 7.0f );
		manualPulse *= std::exp( -dt / 0.2f );
		if( Val( "Pulse" ) > 0.5f ) manualPulse = 1.0f;
		float beat = 0.0f;
		if( src == 0 || src == 2 ) beat = std::max( beat, bpmPulse );
		if( src == 1 || src == 2 ) beat = std::max( beat, audio.kick * R );
		beat = std::max( beat, manualPulse );

		// ---------------------------------------------------------- dinâmica -> intensidade
		float dynK  = Val( "DynIntensity" ) * R;
		float dynMul = 1.0f + dynK * ( audio.dyn - 0.5f ) * 1.2f; // breakdown mais calmo, drop mais intenso

		// ---------------------------------------------------------- tempo de animação
		float rate = Val( "Speed" );
		if( Val( "TempoSync" ) > 0.5f ) rate *= curBpm / 120.0f;
		rate *= 1.0f + Val( "MidSpeed" ) * R * audio.mid * 1.5f;
		rate *= std::max( 0.2f, dynMul );
		animT += dt * rate;
		rotA += dt * Val( "Rotate" ) * 0.6f;

		// ---------------------------------------------------------- cor
		if( audio.kickOnset ) palTarget += Val( "KickColor" ) * R * 0.25f;
		palAcc += ( palTarget - palAcc ) * ( 1.0f - std::exp( -dt / 0.08f ) );
		palCycle += dt * Val( "PalCycle" ) * 0.15f;
		float palShift = Val( "PalShift" ) + palCycle + palAcc + Val( "ToneColor" ) * R * ( audio.tone - 0.4f ) * 0.8f;

		float zoom   = 1.0f + Val( "BassZoom" ) * R * audio.bass * 0.35f + Val( "BeatPulse" ) * beat * 0.1f;
		float scaleK = 1.0f / ( Val( "Scale" ) * zoom );
		float det    = std::clamp( Val( "Detail" ) + Val( "HighDetail" ) * R * audio.high * 0.6f, 0.0f, 1.0f );
		float bright = Val( "Brightness" ) * ( 1.0f + Val( "LevelBright" ) * R * ( audio.level - 0.5f ) * 0.8f ) * dynMul
		             + Val( "BeatPulse" ) * beat * 0.2f;
		float flash  = Val( "KickFlash" ) * R * audio.kick * 0.45f + manualPulse * Val( "BeatPulse" ) * 0.3f;

		// ---------------------------------------------------------- uniforms
		shader.Set( "uT", animT );
		shader.Set( "uFade", fade );
		shader.Set( "uBlendOn", blendEng >= 0 ? 1.0f : 0.0f );
		shader.Set( "uScaleK", scaleK );
		shader.Set( "uRotA", rotA );
		shader.Set( "uDet", det );
		shader.Set( "uPalShift", palShift );
		shader.Set( "uBright", std::max( 0.0f, bright ) );
		shader.Set( "uFlash", flash );
		shader.Set( "uSym", (float)sym );
		shader.Set( "uSlices", (float)slices );
		shader.Set( "aBass", audio.bass );
		shader.Set( "aMid", audio.mid );
		shader.Set( "aHigh", audio.high );
		shader.Set( "aLvl", audio.level );
		shader.Set( "aKick", audio.kick );
		shader.Set( "aSnare", audio.snare );
		shader.Set( "aHat", audio.hat );
		shader.Set( "aDyn", audio.dyn );
		shader.Set( "aBeat", beat );
		shader.Set( "uEngR", Val( "EngReact" ) * R );
		shader.Set( "uMeterOn", Val( "Meter" ) );

		float le[ 3 ] = { (float)curEng, (float)prevEng, (float)std::max( blendEng, 0 ) };
		float lp[ 3 ] = { (float)curPal, (float)prevPal, (float)curPal };
		float ls[ 3 ] = { curSeed, prevSeed, curSeed + 17.0f };
		glUniform1fv( locLE, 3, le );
		glUniform1fv( locLP, 3, lp );
		glUniform1fv( locLS, 3, ls );
		// o shader usa o espectro *0..1; a reactividade dos motores é aplicada lá (uEngR)
		glUniform1fv( locSpec, AudioAnalyzer::kBands, audio.spec );
	}

private:
	std::shared_ptr< ParamFFT > fftParam;
	AudioAnalyzer audio;
	std::mt19937 rng;
	std::set< int > seen;
	GLint locSpec = -1, locLE = -1, locLP = -1, locLS = -1;

	bool first = true;
	int lastP[ 6 ] = { -1, -1, -1, -2, -1, -1 };
	int curEng = 0, curPal = 0, prevEng = 0, prevPal = 0, blendEng = -1, sym = 0, slices = 6;
	float curSeed = 0, prevSeed = 0, fade = 1, fadeDur = 0;
	float animT = 0, rotA = 0, palAcc = 0, palTarget = 0, palCycle = 0, manualPulse = 0;
	float lastBarPhase = 0, prevBp = 0, barPhaseStill = 0, internalBar = 0;
	long barCount = 0;
	float dbgT = 0;

	float Val( const char* name ) { return GetParam( name )->GetValue(); }

	static const char* groupOf( int e )
	{
		for( int g = 0; g < 7; ++g )
			if( e < kGroupStart[ g + 1 ] ) return kGroups[ g ];
		return "";
	}
	static int groupIndex( int e )
	{
		for( int g = 0; g < 7; ++g )
			if( e < kGroupStart[ g + 1 ] ) return g;
		return 0;
	}

	void StartTransition( int eng, int pal, float seed, float dur )
	{
		// mistura em curso: congela o estado visível como "anterior"
		prevEng  = fade < 0.5f ? prevEng : curEng;
		prevPal  = fade < 0.5f ? prevPal : curPal;
		prevSeed = fade < 0.5f ? prevSeed : curSeed;
		curEng = eng; curPal = pal; curSeed = seed;
		fadeDur = dur;
		fade    = dur > 0.0f ? 0.0f : 1.0f;
	}

	// Escolhe nova combinação (motor, paleta, blend, simetria) sem repetir até esgotar
	void Surprise( float dur, bool sameGroup )
	{
		const int nE = (int)kEngines.size(), nP = 14; // a paleta Custom só por escolha manual
		std::uniform_int_distribution< int > dE( 0, nE - 1 ), dP( 0, nP - 1 ), dS( 0, 999 );
		std::uniform_real_distribution< float > u( 0.0f, 1.0f );
		int g = groupIndex( curEng );
		int e = curEng, p = curPal, b = -1, key = 0;
		for( int tries = 0; tries < 60; ++tries )
		{
			e = sameGroup ? kGroupStart[ g ] + dE( rng ) % ( kGroupStart[ g + 1 ] - kGroupStart[ g ] ) : dE( rng );
			p = dP( rng );
			b = u( rng ) < 0.4f ? dE( rng ) : -1;
			key = ( e * 16 + p ) * 64 + ( b + 1 );
			if( e != curEng && !seen.count( key ) ) break;
		}
		if( seen.size() > 4000 ) seen.clear();
		seen.insert( key );
		float r = u( rng );
		sym     = r < 0.55f ? 0 : ( r < 0.7f ? 1 : ( r < 0.8f ? 3 : 4 ) );
		slices  = 3 + dS( rng ) % 10;
		blendEng = b;
		StartTransition( e, p, (float)dS( rng ), dur );
	}

	template< typename T >
	void Add( std::shared_ptr< T > p, const char* displayName, const char* group )
	{
		AddParam( p );
		unsigned idx = (unsigned)params.size() - 1;
		SetParamDisplayName( idx, displayName, false );
		SetParamGroup( idx, group );
	}
	void AddColor( const char* name, const char* display, float hue )
	{
		// como AddHueColorParam, mas com valores por defeito (o host lê-os no AddParam)
		std::string n = name;
		AddParam( Param::Create( n, FF_TYPE_HUE, hue ) );
		AddParam( Param::Create( n + "_saturation", FF_TYPE_SATURATION, 0.85f ) );
		AddParam( Param::Create( n + "_brightness", FF_TYPE_BRIGHTNESS, 1.0f ) );
		AddParam( Param::Create( n + "_alpha", FF_TYPE_ALPHA, 1.0f ) );
		unsigned first = (unsigned)params.size() - 4;
		SetParamDisplayName( first, display, false );
		for( unsigned k = first; k < params.size(); ++k ) SetParamGroup( k, "Color" );
	}
};

static PluginInstance p = Source::CreatePlugin< GenerativeArena >( [] {
	PluginInfo info( "TVGA", "GenerativeArena" );
	info.description  = "Fundos generativos em tempo real (39 motores, paletas, blend, simetria, autopilot) que reagem as frequencias e a dinamica do audio.";
	info.about        = "GenerativeArena by Tiago Ventura";
	info.majorVersion = 1;
	info.minorVersion = 0;
	return info;
}() );
