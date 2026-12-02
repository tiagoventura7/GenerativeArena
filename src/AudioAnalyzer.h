#pragma once
// Análise de áudio a partir do buffer FFT que o Resolume envia ao plugin.
//
//  - 24 bandas logarítmicas (30 Hz – 16 kHz) para os motores de espectro
//  - envelopes Bass / Mid / High / Level com ganho automático (adapta-se ao volume da sala)
//  - deteção de onsets por fluxo espectral: Kick (graves), Snare (médios), Hat (agudos)
//  - dinâmica: compara o volume dos últimos ~0,4 s com os últimos ~10 s
//    (0 = breakdown / parte calma, 1 = drop / refrão) e deteta "drops"
//  - tom (centróide espectral) 0 = escuro/grave, 1 = brilhante/agudo
#include <vector>
#include <cmath>
#include <algorithm>

class AudioAnalyzer
{
public:
	static constexpr int kBands = 24;

	struct Settings
	{
		float gain        = 1.0f; // ganho de entrada
		bool autoGain     = true;
		float smoothing   = 0.5f; // 0 = nervoso, 1 = suave
		float sensitivity = 0.5f; // onsets: 0 = só batidas fortes, 1 = tudo
	};

	// saídas (0..1)
	float spec[ kBands ] = {};
	float bass = 0, mid = 0, high = 0, level = 0;
	float kick = 0, snare = 0, hat = 0;
	float dyn = 0.5f, tone = 0.5f;
	bool kickOnset = false, snareOnset = false, hatOnset = false;
	bool drop = false;

	void Process( const std::vector< float >& fft, float sampleRate, float dt, const Settings& s )
	{
		kickOnset = snareOnset = hatOnset = drop = false;
		if( dt <= 0.0f ) return;
		dt = std::min( dt, 0.1f );
		const int n = (int)fft.size();
		if( n < 16 ) return;
		if( sampleRate <= 0.0f ) sampleRate = 44100.0f;
		const float binHz = sampleRate * 0.5f / (float)n;

		// --- bandas brutas
		float raw[ kBands ];
		float tot = 0.0f, gB = 0, gM = 0, gH = 0;
		int nB = 0, nM = 0, nH = 0;
		for( int b = 0; b < kBands; ++b )
		{
			float f0 = 30.0f * std::pow( 16000.0f / 30.0f, (float)b / kBands );
			float f1 = 30.0f * std::pow( 16000.0f / 30.0f, (float)( b + 1 ) / kBands );
			int i0   = std::clamp( (int)( f0 / binHz ), 0, n - 1 );
			int i1   = std::clamp( (int)( f1 / binHz ), i0 + 1, n );
			float e  = 0.0f;
			for( int i = i0; i < i1; ++i ) e += fft[ i ] * fft[ i ];
			raw[ b ] = std::sqrt( e / (float)( i1 - i0 ) ) * s.gain;
			tot += raw[ b ] * raw[ b ];
			float fc = std::sqrt( f0 * f1 );
			if( fc < 160.0f ) { gB += raw[ b ]; ++nB; }
			else if( fc < 2500.0f ) { gM += raw[ b ]; ++nM; }
			else { gH += raw[ b ]; ++nH; }
		}
		float rawLvl  = std::sqrt( tot / kBands );
		float rawBass = nB ? gB / nB : 0, rawMid = nM ? gM / nM : 0, rawHigh = nH ? gH / nH : 0;

		// --- referência (ganho automático): picos que descem lentamente
		const float decay = std::exp( -dt / 8.0f );
		const float floorRef = 0.01f; // silêncio não é amplificado até ao máximo
		float mx = *std::max_element( raw, raw + kBands );
		peakAll = std::max( { peakAll * decay, mx, floorRef } );
		for( int b = 0; b < kBands; ++b ) peakBand[ b ] = std::max( { peakBand[ b ] * decay, raw[ b ], floorRef } );
		peakB = std::max( { peakB * decay, rawBass, floorRef } );
		peakM = std::max( { peakM * decay, rawMid, floorRef } );
		peakH = std::max( { peakH * decay, rawHigh, floorRef } );
		peakL = std::max( { peakL * decay, rawLvl, floorRef } );
		auto ref = [ & ]( float pk ) { return s.autoGain ? pk : 0.25f; };

		// --- envelopes (ataque rápido, release mais lento)
		const float ta = 0.005f + s.smoothing * 0.06f;
		const float tr = 0.04f + s.smoothing * 0.5f;
		auto env = [ & ]( float& st, float target ) {
			float tau = target > st ? ta : tr;
			st += ( target - st ) * ( 1.0f - std::exp( -dt / tau ) );
		};
		float wsum = 0, csum = 0;
		for( int b = 0; b < kBands; ++b )
		{
			float r   = s.autoGain ? 0.4f * peakAll + 0.6f * peakBand[ b ] : 0.25f;
			float nv  = std::pow( std::clamp( raw[ b ] / r, 0.0f, 1.0f ), 0.8f );
			env( spec[ b ], nv );
			wsum += nv;
			csum += nv * (float)b;
		}
		env( bass, std::clamp( rawBass / ref( peakB ), 0.0f, 1.0f ) );
		env( mid, std::clamp( rawMid / ref( peakM ), 0.0f, 1.0f ) );
		env( high, std::clamp( rawHigh / ref( peakH ), 0.0f, 1.0f ) );
		env( level, std::clamp( rawLvl / ref( peakL ), 0.0f, 1.0f ) );
		if( wsum > 0.5f ) tone += ( csum / wsum / ( kBands - 1 ) - tone ) * ( 1.0f - std::exp( -dt / 0.8f ) );

		// --- onsets (fluxo espectral em escala log)
		float fK = 0, fS = 0, fH = 0;
		for( int b = 0; b < kBands; ++b )
		{
			float lc = std::log( 1.0f + 50.0f * raw[ b ] / ref( peakAll ) );
			float d  = std::max( 0.0f, lc - prevLog[ b ] );
			prevLog[ b ] = lc;
			float fc = 30.0f * std::pow( 16000.0f / 30.0f, ( b + 0.5f ) / kBands );
			if( fc < 150.0f ) fK += d;
			else if( fc > 200.0f && fc < 4000.0f ) fS += d;
			else if( fc > 6000.0f ) fH += d;
		}
		const bool loud = rawLvl > floorRef * 0.3f;
		kickOnset  = onset( od[ 0 ], fK, dt, 0.20f, s.sensitivity ) && loud;
		snareOnset = onset( od[ 1 ], fS, dt, 0.12f, s.sensitivity ) && loud;
		hatOnset   = onset( od[ 2 ], fH, dt, 0.06f, s.sensitivity ) && loud;
		pulse( kick, kickOnset, dt, 0.18f );
		pulse( snare, snareOnset, dt, 0.12f );
		pulse( hat, hatOnset, dt, 0.07f );

		// --- dinâmica (curto vs longo prazo) e drops
		shortE += ( rawLvl - shortE ) * ( 1.0f - std::exp( -dt / 0.4f ) );
		longE += ( rawLvl - longE ) * ( 1.0f - std::exp( -dt / 10.0f ) );
		float ratio = longE > 1e-5f ? shortE / longE : 0.0f;
		float target = std::clamp( ( ratio - 0.45f ) / ( 1.35f - 0.45f ), 0.0f, 1.0f );
		if( rawLvl < floorRef * 0.3f ) target = 0.0f; // silêncio = calmo
		target = target * target * ( 3.0f - 2.0f * target );
		dyn += ( target - dyn ) * ( 1.0f - std::exp( -dt / 0.3f ) );

		quietTime = dyn < 0.35f ? quietTime + dt : std::max( 0.0f, quietTime - dt * 0.25f );
		sinceDrop += dt;
		if( quietTime > 2.0f && dyn > 0.7f && sinceDrop > 8.0f )
		{
			drop      = true;
			sinceDrop = 0.0f;
			quietTime = 0.0f;
		}
	}

private:
	struct OnsetDet
	{
		float mean = 0, dev = 0, since = 1;
	};
	OnsetDet od[ 3 ];
	float peakAll = 0.01f, peakBand[ kBands ] = {}, peakB = 0.01f, peakM = 0.01f, peakH = 0.01f, peakL = 0.01f;
	float prevLog[ kBands ] = {};
	float shortE = 0, longE = 0, quietTime = 0, sinceDrop = 100;

	static bool onset( OnsetDet& o, float flux, float dt, float refractory, float sens )
	{
		o.since += dt;
		float k   = 0.6f + ( 1.0f - sens ) * 2.6f;
		float thr = o.mean + k * o.dev + 0.05f;
		bool hit  = flux > thr && o.since > refractory;
		if( hit ) o.since = 0;
		float a = 1.0f - std::exp( -dt / 0.8f );
		o.mean += ( flux - o.mean ) * a;
		o.dev += ( std::fabs( flux - o.mean ) - o.dev ) * a;
		return hit;
	}
	static void pulse( float& v, bool hit, float dt, float tau )
	{
		v *= std::exp( -dt / tau );
		if( hit ) v = 1.0f;
	}
};
