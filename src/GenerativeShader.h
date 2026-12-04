#pragma once
// Fragment shader do GenerativeArena.
// O ffglquickstart junta-lhe à frente: #version, fragColor, resolution, time,
// bpm, phase, i_uv e um "uniform" por cada parâmetro registado no plugin.
//
// Coordenadas: p em fracções da ALTURA do frame, centradas (y em [-0.5, 0.5],
// x em [-aspect/2, aspect/2]). Assim os motores ocupam ecrãs ultrawide inteiros.
//
// Cada motor devolve vec3( v, a, w ):
//   v = posição na paleta (cíclica), a = intensidade, w = branco aditivo (núcleos de luz)

static const char* kGenerativeFragment = R"GLSL(
// ------------------------------------------------------------ estado (C++)
uniform float uT;          // tempo de animação (já modulado por áudio / BPM)
uniform float uLE[ 3 ];    // motor por camada: 0 = actual, 1 = anterior (transição), 2 = blend
uniform float uLP[ 3 ];    // paleta por camada
uniform float uLS[ 3 ];    // variação (seed) por camada
uniform float uFade;       // 0..1 transição anterior -> actual
uniform float uBlendOn;    // 1 se há motor de blend
uniform float uScaleK;     // multiplicador de coordenadas (escala + zoom áudio + pulso)
uniform float uRotA;       // ângulo acumulado
uniform float uDet;        // detalhe 0..1 (Detail + High->Detail)
uniform float uPalShift;   // deslocamento de paleta (shift + ciclo + saltos no kick + tom)
uniform float uBright;     // brilho final (Brightness * dinâmica * nível)
uniform float uFlash;      // flash branco (kick / pulso)
uniform float uSym;        // simetria efectiva
uniform float uSlices;

// ------------------------------------------------------------ áudio (C++)
uniform float aBass, aMid, aHigh, aLvl;   // envelopes normalizados 0..1 (já x reactividade)
uniform float aKick, aSnare, aHat;        // pulsos de onset 0..1 (decaem)
uniform float aDyn;                       // dinâmica: 0 = breakdown, 1 = drop
uniform float aBeat;                      // pulso de batida (BPM / kick)
uniform float uEngR;                      // reacção própria dos motores
uniform float aSpec[ 24 ];                // espectro em 24 bandas logarítmicas 0..1
uniform float uMeterOn;

const float PI  = 3.14159265;
const float TAU = 6.28318531;

// ------------------------------------------------------------ utilidades
float h11( float n ) { return fract( sin( n * 127.1 + 311.7 ) * 43758.5453 ); }
float h21( vec2 p ) { return fract( sin( dot( p, vec2( 12.9898, 78.233 ) ) ) * 43758.5453 ); }
vec2 h22( vec2 p )
{
	p = vec2( dot( p, vec2( 127.1, 311.7 ) ), dot( p, vec2( 269.5, 183.3 ) ) );
	return fract( sin( p ) * 43758.5453 );
}
mat2 rot( float a ) { float c = cos( a ), s = sin( a ); return mat2( c, -s, s, c ); }

float vnoise( vec2 p )
{
	vec2 i = floor( p ), f = fract( p );
	f      = f * f * ( 3.0 - 2.0 * f );
	float a = h21( i ), b = h21( i + vec2( 1, 0 ) ), c = h21( i + vec2( 0, 1 ) ), d = h21( i + vec2( 1, 1 ) );
	return mix( mix( a, b, f.x ), mix( c, d, f.x ), f.y );
}
float fbm( vec2 p )
{
	int oct = 3 + int( uDet * 4.0 );
	float s = 0.0, amp = 0.5;
	for( int i = 0; i < 7; i++ )
	{
		if( i >= oct ) break;
		s += amp * vnoise( p );
		p = rot( 0.6 ) * p * 2.03 + 11.7;
		amp *= 0.5;
	}
	return s;
}
float spec( float x ) // x 0..1 -> espectro interpolado
{
	float f = clamp( x, 0.0, 1.0 ) * 23.0;
	int i   = int( floor( f ) );
	int j   = min( i + 1, 23 );
	return mix( aSpec[ i ], aSpec[ j ], fract( f ) );
}
float sdBox( vec2 p, vec2 b ) { vec2 q = abs( p ) - b; return length( max( q, 0.0 ) ) + min( max( q.x, q.y ), 0.0 ); }
float sdSeg( vec2 p, vec2 a, vec2 b )
{
	vec2 pa = p - a, ba = b - a;
	return length( pa - ba * clamp( dot( pa, ba ) / dot( ba, ba ), 0.0, 1.0 ) );
}
float sdPoly( vec2 p, float n, float r )
{
	float a  = atan( p.x, p.y ) + PI;
	float s  = TAU / n;
	return cos( floor( 0.5 + a / s ) * s - a ) * length( p ) - r;
}
float glow( float d, float k ) { return exp( -abs( d ) * k ); }

// ------------------------------------------------------------ paletas
const vec3 PALS[ 56 ] = vec3[ 56 ](
	vec3( 1.0, 0.0, 0.6 ),  vec3( 0.1, 0.2, 1.0 ),  vec3( 0.0, 1.0, 0.9 ),  vec3( 0.6, 0.0, 1.0 ),   // Neon
	vec3( 1.0, 0.35, 0.1 ), vec3( 1.0, 0.1, 0.35 ), vec3( 0.45, 0.05, 0.5 ), vec3( 1.0, 0.75, 0.2 ), // Sunset
	vec3( 0.0, 0.15, 0.4 ), vec3( 0.0, 0.55, 0.8 ), vec3( 0.2, 0.9, 0.9 ),  vec3( 0.05, 0.3, 0.6 ),  // Ocean
	vec3( 0.6, 0.02, 0.0 ), vec3( 1.0, 0.3, 0.0 ),  vec3( 1.0, 0.8, 0.1 ),  vec3( 1.0, 0.1, 0.0 ),   // Fire
	vec3( 0.7, 0.9, 1.0 ),  vec3( 0.3, 0.6, 1.0 ),  vec3( 1.0, 1.0, 1.0 ),  vec3( 0.2, 0.35, 0.8 ),  // Ice
	vec3( 0.05, 0.35, 0.1 ), vec3( 0.4, 0.8, 0.2 ), vec3( 0.9, 0.9, 0.4 ),  vec3( 0.1, 0.55, 0.4 ),  // Forest
	vec3( 1.0, 0.5, 0.8 ),  vec3( 0.6, 0.8, 1.0 ),  vec3( 1.0, 0.95, 0.6 ), vec3( 0.75, 0.6, 1.0 ),  // Candy
	vec3( 0.5, 0.3, 0.05 ), vec3( 1.0, 0.8, 0.3 ),  vec3( 1.0, 0.95, 0.75 ), vec3( 0.8, 0.5, 0.1 ),  // Gold
	vec3( 0.0, 1.0, 0.6 ),  vec3( 0.0, 0.4, 1.0 ),  vec3( 0.9, 0.0, 1.0 ),  vec3( 0.0, 0.9, 1.0 ),   // Cyber
	vec3( 1.0, 0.45, 0.75 ), vec3( 0.45, 0.3, 1.0 ), vec3( 0.2, 0.9, 1.0 ), vec3( 1.0, 0.6, 0.5 ),   // Vapor
	vec3( 0.08 ),           vec3( 0.5 ),            vec3( 1.0 ),            vec3( 0.3 ),             // Mono
	vec3( 1.0, 0.1, 0.1 ),  vec3( 1.0, 0.9, 0.1 ),  vec3( 0.1, 1.0, 0.4 ),  vec3( 0.2, 0.3, 1.0 ),   // Rainbow
	vec3( 0.2, 0.0, 0.0 ),  vec3( 0.9, 0.15, 0.0 ), vec3( 1.0, 0.55, 0.1 ), vec3( 0.5, 0.02, 0.05 ), // Lava
	vec3( 1.0, 0.85, 0.6 ), vec3( 0.55, 0.25, 0.75 ), vec3( 0.2, 0.3, 0.8 ), vec3( 1.0, 0.6, 0.35 )  // Worship
);

vec3 palette( int id, float x )
{
	x = fract( x );
	if( id >= 14 ) // Custom: 3 cores
	{
		float f = x * 3.0;
		int i   = int( floor( f ) );
		vec3 c0 = i == 0 ? CustomA.rgb : ( i == 1 ? CustomB.rgb : CustomC.rgb );
		vec3 c1 = i == 0 ? CustomB.rgb : ( i == 1 ? CustomC.rgb : CustomA.rgb );
		return mix( c0, c1, smoothstep( 0.0, 1.0, fract( f ) ) );
	}
	float f = x * 4.0;
	int i   = int( floor( f ) );
	return mix( PALS[ id * 4 + i ], PALS[ id * 4 + ( i + 1 ) % 4 ], smoothstep( 0.0, 1.0, fract( f ) ) );
}

// ------------------------------------------------------------ motores
vec3 engine( int id, vec2 p, float t, float sd )
{
	float asp = resolution.x / resolution.y;
	float B = aBass * uEngR, M = aMid * uEngR, H = aHigh * uEngR, K = aKick * uEngR, L = aLvl * uEngR;
	vec2 so = vec2( h11( sd ), h11( sd + 7.0 ) ) * 40.0; // deslocamento por variação
	float r = length( p ), an = atan( p.y, p.x );
	float v = 0.0, a = 0.0, w = 0.0;

	// ===================== ORGANIC
	if( id == 0 ) // Mist
	{
		vec2 q = vec2( fbm( p * 2.0 + so + t * 0.10 ), fbm( p * 2.0 + so + vec2( 5.2, 1.3 ) - t * 0.12 ) );
		float f = fbm( p * 2.0 + so + ( 3.0 + B * 2.0 ) * q + t * 0.05 );
		v = f + 0.4 * q.x;
		a = smoothstep( 0.15, 0.85, f ) * 0.9 + 0.1 + L * 0.3;
	}
	else if( id == 1 ) // Aurora
	{
		for( int i = 0; i < 4; i++ )
		{
			float fi = float( i );
			float y  = -0.1 + fi * 0.08 + 0.15 * sin( p.x * ( 1.5 + fi * 0.4 ) + t * ( 0.3 + fi * 0.1 ) + so.x ) + 0.1 * fbm( vec2( p.x * 2.0 + t * 0.2, fi + so.y ) );
			float d  = p.y - y;
			float c  = exp( -max( d, 0.0 ) * ( 6.0 - B * 3.0 ) ) * smoothstep( -0.02, 0.0, d ) * ( 0.6 + 0.4 * vnoise( vec2( p.x * 30.0, t * 2.0 + fi ) ) );
			a += c * 0.6;
			v += c * ( fi * 0.22 + p.x * 0.1 );
		}
		v = v / max( a, 1e-3 ) + t * 0.02;
		a = min( a, 1.2 ) * ( 0.8 + M * 0.5 );
	}
	else if( id == 2 ) // Liquid
	{
		vec2 q = p * 2.0 + so * 0.1;
		float amp = 0.35 + B * 0.4;
		for( int i = 0; i < 6; i++ )
		{
			float fi = float( i );
			q += amp * sin( q.yx * ( 1.4 + fi * 0.35 ) + t * ( 0.5 + fi * 0.12 ) + fi );
		}
		v = 0.5 + 0.5 * sin( q.x + q.y );
		a = 0.55 + 0.45 * cos( length( q - p ) * 1.5 );
	}
	else if( id == 3 ) // Nebula
	{
		float f = fbm( p * 1.6 + so + vec2( t * 0.04, -t * 0.03 ) );
		float g = 1.0 - abs( fbm( p * 3.0 - so + f * 2.0 + t * 0.05 ) * 2.0 - 1.0 );
		v = f * 1.2 + g * 0.3;
		a = pow( f, 1.6 ) * 1.6 + pow( g, 6.0 ) * 0.6 * ( 1.0 + M );
		vec2 sc = p * 60.0;
		float st = h21( floor( sc ) + sd );
		w = step( 0.985, st ) * smoothstep( 0.5, 0.0, length( fract( sc ) - 0.5 ) ) * ( 0.6 + H * 1.5 );
	}
	else if( id == 4 ) // Lava
	{
		float f = 0.0, vi = 0.0;
		for( int i = 0; i < 7; i++ )
		{
			float fi = float( i ) + sd;
			vec2 c   = vec2( sin( t * ( 0.3 + 0.1 * h11( fi ) ) + fi * 2.1 ) * asp * 0.4, sin( t * ( 0.25 + 0.1 * h11( fi + 3.0 ) ) + fi * 1.3 ) * 0.38 );
			float rr = ( 0.07 + 0.05 * h11( fi + 9.0 ) ) * ( 1.0 + B * 0.6 );
			float k  = rr * rr / max( dot( p - c, p - c ), 1e-4 );
			f += k;
			vi += k * h11( fi + 5.0 );
		}
		v = vi / f + t * 0.02;
		a = smoothstep( 0.9, 1.3, f ) * 0.85 + smoothstep( 0.4, 1.0, f ) * 0.15;
		w = smoothstep( 3.0, 8.0, f ) * 0.3;
	}
	else if( id == 5 ) // Silk
	{
		float n  = fbm( p * 1.3 + so + t * 0.08 );
		float y  = p.y + n * ( 0.6 + B * 0.4 );
		float ln = sin( y * ( 25.0 + uDet * 40.0 ) + t * 0.5 );
		v = n + p.x * 0.15;
		a = smoothstep( 0.2, 1.0, ln ) * ( 0.4 + 0.6 * n ) + 0.08;
		w = smoothstep( 0.97, 1.0, ln ) * 0.15 * ( 1.0 + H );
	}
	else if( id == 6 ) // Ocean
	{
		float h = 0.0;
		for( int i = 0; i < 5; i++ )
		{
			float fi = float( i ) + 1.0;
			h += sin( p.x * fi * 2.3 + t * ( 0.6 + fi * 0.15 ) + so.x * fi ) * 0.09 / fi;
		}
		h *= 1.0 + B * 1.5;
		float d = p.y - h;
		v = d * 0.8 + 0.3 + t * 0.01;
		a = smoothstep( 0.02, -0.02, d ) * ( 0.5 + 0.5 * exp( d * 4.0 ) ) + exp( -abs( d ) * 40.0 ) * 0.6;
		w = exp( -abs( d ) * 120.0 ) * 0.3 * ( 1.0 + H );
	}
	// ===================== GEOMETRIC
	else if( id == 7 ) // Tunnel
	{
		float u = 0.35 / max( r, 0.01 ) + t * 0.6;
		float s = an / TAU * ( 6.0 + floor( uDet * 10.0 ) );
		float c = step( 0.5, fract( u ) ) == step( 0.5, fract( s ) ) ? 1.0 : 0.25;
		v = u * 0.1 + an / TAU;
		a = c * smoothstep( 0.0, 0.35, r ) * ( 1.0 + K * 0.8 );
		w = glow( fract( u ) - 0.5, 30.0 ) * 0.0;
	}
	else if( id == 8 ) // Hex Grid
	{
		vec2 hs = vec2( 1.0, 1.7320508 );
		vec2 q  = p * ( 6.0 + uDet * 8.0 );
		vec2 a1 = mod( q, hs ) - hs * 0.5, a2 = mod( q - hs * 0.5, hs ) - hs * 0.5;
		vec2 g  = dot( a1, a1 ) < dot( a2, a2 ) ? a1 : a2;
		vec2 id2 = q - g;
		vec2 ag = abs( g );
		float e = 0.5 - max( dot( ag, normalize( hs ) ), ag.x );
		float hh = h21( id2 + sd );
		float wave = sin( length( id2 ) * 0.5 - t * 2.0 ) * 0.5 + 0.5;
		float lit = smoothstep( 0.6, 1.0, wave * 0.7 + hh * 0.3 + B * 0.5 );
		v = hh * 0.5 + length( id2 ) * 0.03 + t * 0.05;
		a = lit * smoothstep( 0.0, 0.08, e ) + glow( e, 40.0 ) * 0.5;
		w = glow( e, 80.0 ) * 0.2 * ( 1.0 + K );
	}
	else if( id == 9 ) // Rings
	{
		float n  = 8.0 + floor( uDet * 16.0 );
		float x  = r * n * 0.9 - t * 0.6;
		float ri = floor( x );
		float sp = spec( fract( ri / n ) );
		float th = 0.1 + 0.35 * ( 0.4 + sp * 1.2 * uEngR );
		float d  = abs( fract( x ) - 0.5 );
		v = ri * 0.07;
		a = smoothstep( th, th - 0.08, d );
		w = glow( d - th, 60.0 ) * 0.15;
	}
	else if( id == 10 ) // Polygons
	{
		float sides = 3.0 + floor( h11( sd ) * 4.0 );
		for( int i = 0; i < 9; i++ )
		{
			float fi = float( i );
			float sz = 0.05 + fi * 0.055 + K * 0.03;
			float d  = sdPoly( rot( t * ( 0.2 + fi * 0.05 ) * ( mod( fi, 2.0 ) * 2.0 - 1.0 ) ) * p, sides, sz );
			float g  = glow( d, 90.0 - uDet * 40.0 );
			a += g;
			v += g * fi * 0.1;
		}
		v = v / max( a, 1e-3 ) + t * 0.03;
		w = a * a * 0.1;
		a = min( a, 1.3 );
	}
	else if( id == 11 ) // Triangles
	{
		vec2 q = p * ( 4.0 + uDet * 8.0 );
		q.x += q.y * 0.57735;
		vec2 c = floor( q ), f = fract( q );
		float up = step( f.x, f.y );
		vec2 cid = c * 2.0 + up;
		float hh = h21( cid + sd );
		float on = step( 0.5, fract( hh + t * 0.15 + B * 0.3 ) );
		float e  = min( min( f.x, f.y ), abs( f.x - f.y ) );
		v = hh * 0.6 + t * 0.02;
		a = mix( 0.12, 1.0, on ) * smoothstep( 0.0, 0.04, e );
		w = glow( e, 60.0 ) * 0.2 * ( 1.0 + K );
	}
	else if( id == 12 ) // Starburst
	{
		float n   = 8.0 + floor( uDet * 24.0 );
		float seg = fract( an / TAU * n + t * 0.05 );
		float ri  = floor( an / TAU * n + t * 0.05 );
		float len = 0.25 + 0.6 * spec( fract( abs( ri ) / n ) ) * ( 0.3 + uEngR );
		float ray = pow( 0.5 + 0.5 * cos( seg * TAU ), 3.0 + uDet * 8.0 );
		v = r * 0.8 + t * 0.05;
		a = ray * smoothstep( len, len * 0.5, r ) + glow( r, 12.0 ) * ( 0.5 + K );
		w = glow( r, 30.0 ) * 0.4;
	}
	else if( id == 13 ) // Truchet
	{
		vec2 q  = p * ( 5.0 + uDet * 8.0 );
		vec2 c  = floor( q ), f = fract( q ) - 0.5;
		if( h21( c + sd ) > 0.5 ) f.x = -f.x;
		float d1 = abs( length( f - 0.5 ) - 0.5 ), d2 = abs( length( f + 0.5 ) - 0.5 );
		float d  = min( d1, d2 );
		float ang = d1 < d2 ? atan( f.y - 0.5, f.x - 0.5 ) : atan( f.y + 0.5, f.x + 0.5 );
		float flow = 0.5 + 0.5 * sin( ang * 4.0 + t * 3.0 + ( c.x + c.y ) * 1.57 );
		v = h21( c ) * 0.4 + t * 0.03;
		a = smoothstep( 0.1 + B * 0.06, 0.06, d ) * ( 0.4 + 0.6 * flow );
		w = glow( d, 70.0 ) * 0.1;
	}
	// ===================== LIGHT & STAGE
	else if( id == 14 ) // Beams
	{
		float n = 4.0 + floor( uDet * 6.0 );
		for( int i = 0; i < 10; i++ )
		{
			float fi = float( i );
			if( fi >= n ) break;
			vec2 o   = vec2( ( ( fi + 0.5 ) / n - 0.5 ) * asp * 0.9, -0.62 );
			float ang = sin( t * ( 0.4 + 0.1 * h11( fi + sd ) ) + fi * 1.7 ) * 0.7;
			vec2 dir = vec2( sin( ang ), cos( ang ) );
			vec2 pp  = p - o;
			float al = dot( pp, dir );
			float d  = abs( pp.x * dir.y - pp.y * dir.x );
			float wdt = 0.015 + al * 0.08;
			float b  = smoothstep( wdt, 0.0, d ) * step( 0.0, al ) * exp( -al * 0.8 );
			float bi = b * ( 0.5 + 0.5 * vnoise( vec2( al * 4.0 - t, fi ) ) ) * ( 0.7 + K * 0.8 );
			a += bi;
			v += bi * fi / n;
			w += smoothstep( wdt * 0.3, 0.0, d ) * step( 0.0, al ) * exp( -al * 2.0 ) * 0.25;
		}
		v = v / max( a, 1e-3 );
		a = min( a, 1.4 ) + fbm( p * 3.0 + t * 0.1 ) * 0.08;
	}
	else if( id == 15 ) // Lasers
	{
		float n = 8.0 + floor( uDet * 16.0 );
		vec2 o  = vec2( sin( t * 0.3 + so.x ) * asp * 0.3, 0.55 );
		vec2 pp = p - o;
		float base = sin( t * 0.7 ) * 0.6;
		for( int i = 0; i < 24; i++ )
		{
			float fi = float( i );
			if( fi >= n ) break;
			float ang = base + ( fi / max( n - 1.0, 1.0 ) - 0.5 ) * ( 1.6 + sin( t * 0.5 ) * 0.8 );
			vec2 dir  = vec2( sin( ang ), -cos( ang ) );
			float d   = abs( pp.x * dir.y - pp.y * dir.x );
			float on  = step( 0.0, dot( pp, dir ) ) * ( 0.5 + 0.5 * step( 0.3, fract( h11( fi + floor( t * 2.0 ) ) + K * 0.5 ) ) );
			float g   = exp( -d * ( 350.0 - H * 150.0 ) ) * on;
			a += g;
			w += exp( -d * 1500.0 ) * on * 0.6;
			v += g * fi / n;
		}
		v = v / max( a, 1e-3 );
		a = min( a, 1.5 );
	}
	else if( id == 16 ) // Strobe Bars
	{
		float n  = 4.0 + floor( uDet * 14.0 );
		float x  = ( p.x / asp + 0.5 ) * n;
		float bi = floor( x );
		float rate = 2.0 + M * 4.0;
		float on = step( 0.55 - K * 0.4, h11( bi * 3.1 + floor( t * rate ) + sd ) );
		float e  = abs( fract( x ) - 0.5 );
		v = bi / n;
		a = on * smoothstep( 0.48, 0.42, e );
		w = a * K * 0.6;
	}
	else if( id == 17 ) // Scanner
	{
		for( int i = 0; i < 3; i++ )
		{
			float fi = float( i );
			float pos = sin( t * ( 0.8 + fi * 0.3 ) + fi * 2.0 + so.x );
			float horiz = mod( fi, 2.0 );
			float d   = horiz > 0.5 ? p.y - pos * 0.45 : p.x - pos * asp * 0.45;
			float g   = glow( d, 25.0 - B * 10.0 ) + glow( d, 200.0 );
			a += g * 0.7;
			v += g * fi * 0.33;
			w += glow( d, 400.0 ) * 0.3;
		}
		v = v / max( a, 1e-3 );
	}
	else if( id == 18 ) // Spotlights
	{
		for( int i = 0; i < 6; i++ )
		{
			float fi = float( i ) + sd;
			vec2 c   = vec2( sin( t * ( 0.35 + 0.15 * h11( fi ) ) + fi * 2.0 ) * asp * 0.4, cos( t * ( 0.3 + 0.1 * h11( fi + 2.0 ) ) + fi * 1.4 ) * 0.33 );
			vec2 d   = p - c;
			float rr = 0.12 + B * 0.04;
			float gobo = 0.75 + 0.25 * cos( atan( d.y, d.x ) * 6.0 + t * 2.0 + fi );
			float s  = smoothstep( rr, rr * 0.6, length( d ) ) * mix( 1.0, gobo, uDet );
			a += s;
			v += s * h11( fi + 4.0 );
			w += smoothstep( rr * 0.4, 0.0, length( d ) ) * 0.2;
		}
		v = v / max( a, 1e-3 );
		a = min( a, 1.3 ) + 0.03;
	}
	else if( id == 19 ) // Outlines (segue a forma do ecrã)
	{
		float n = 3.0 + floor( uDet * 8.0 );
		for( int i = 0; i < 12; i++ )
		{
			float fi = float( i );
			if( fi >= n ) break;
			float s  = fract( fi / n + t * 0.08 );
			vec2 b   = vec2( asp * 0.5, 0.5 ) * s * ( 1.0 + B * 0.08 );
			float d  = sdBox( p, b - 0.02 * s );
			float g  = glow( d, 120.0 ) * smoothstep( 0.0, 0.15, s ) * smoothstep( 1.0, 0.85, s );
			a += g;
			v += g * s;
			w += glow( d, 600.0 ) * 0.4 * smoothstep( 1.0, 0.85, s );
		}
		v = v / max( a, 1e-3 ) + t * 0.02;
		a = min( a, 1.4 );
	}
	// ===================== PATTERNS
	else if( id == 20 ) // Checker Warp
	{
		vec2 q = p * ( 4.0 + uDet * 8.0 );
		q += 0.4 * ( 1.0 + B ) * sin( q.yx * 0.7 + t );
		vec2 f = fract( q ) - 0.5;
		float c = sign( f.x * f.y );
		float e = min( abs( f.x ), abs( f.y ) );
		v = c * 0.25 + length( q ) * 0.02 + t * 0.02;
		a = ( c > 0.0 ? 1.0 : 0.15 ) * smoothstep( 0.0, 0.03, e );
	}
	else if( id == 21 ) // Stripes
	{
		vec2 q = rot( 0.6 + so.x ) * p;
		float x = q.x * ( 6.0 + uDet * 20.0 ) + sin( q.y * 3.0 + t ) * ( 0.8 + B ) - t * 1.5;
		float th = 0.3 + 0.2 * sin( q.y * 2.0 + t * 0.7 );
		v = floor( x ) * 0.13;
		a = smoothstep( th, th - 0.05, abs( fract( x ) - 0.5 ) );
	}
	else if( id == 22 ) // Dots (halftone)
	{
		float n = 14.0 + uDet * 30.0;
		vec2 q  = p * n;
		vec2 c  = floor( q ) + 0.5;
		float f = fbm( c / n * 2.0 + so + t * 0.15 );
		float rr = 0.5 * smoothstep( 0.25, 0.85, f + B * 0.25 );
		float d = length( q - c );
		v = f + t * 0.02;
		a = smoothstep( rr, rr - 0.06, d );
	}
	else if( id == 23 ) // Moiré
	{
		float k = 40.0 + uDet * 80.0;
		vec2 c1 = vec2( sin( t * 0.3 ), cos( t * 0.2 ) ) * 0.15 * ( 1.0 + B );
		vec2 c2 = -c1;
		float m = sin( length( p - c1 ) * k ) * sin( length( p - c2 ) * k );
		v = length( p ) * 0.5 + t * 0.03;
		a = smoothstep( 0.0, 0.4, m );
	}
	else if( id == 24 ) // Plasma
	{
		vec2 q = p * ( 2.0 + uDet * 3.0 );
		float s = sin( q.x * 2.0 + t ) + sin( q.y * 2.0 + t * 0.7 ) + sin( ( q.x + q.y ) * 1.5 + t * 1.2 ) + sin( length( q + so * 0.05 ) * 2.5 - t * 1.4 );
		v = s * 0.125 + 0.5 + B * 0.2;
		a = 0.85 + 0.15 * sin( s * 2.0 );
	}
	else if( id == 25 ) // Voronoi
	{
		vec2 q  = p * ( 4.0 + uDet * 8.0 );
		vec2 ip = floor( q ), fp = fract( q );
		float d1 = 8.0, d2 = 8.0;
		vec2 cid = vec2( 0 );
		for( int y = -1; y <= 1; y++ )
			for( int x = -1; x <= 1; x++ )
			{
				vec2 g = vec2( x, y );
				vec2 o = h22( ip + g + sd );
				o      = 0.5 + 0.4 * sin( t * 0.8 + TAU * o );
				float d = length( g + o - fp );
				if( d < d1 ) { d2 = d1; d1 = d; cid = ip + g; }
				else if( d < d2 ) d2 = d;
			}
		float e  = d2 - d1;
		float hh = h21( cid + sd );
		float flash = step( 1.0 - K * 0.6, hh );
		v = hh * 0.8 + t * 0.02;
		a = ( 0.35 + 0.65 * smoothstep( 0.6, 0.0, d1 ) ) * smoothstep( 0.0, 0.06, e ) + flash * 0.6;
		w = glow( e, 60.0 ) * 0.3;
	}
	// ===================== GRADIENTS
	else if( id == 26 ) // Linear Sweep
	{
		vec2 q = rot( so.x ) * p;
		v = q.x * 0.35 + t * 0.06 + 0.05 * sin( q.y * 3.0 + t );
		a = 0.9 + 0.1 * sin( q.x * 3.0 - t ) + L * 0.2;
	}
	else if( id == 27 ) // Radial Glow
	{
		v = r * 0.7 - t * 0.06;
		a = 0.35 + 0.65 * exp( -r * ( 2.5 - B * 1.5 ) );
		w = exp( -r * 12.0 ) * 0.3 * ( 1.0 + K );
	}
	else if( id == 28 ) // Conic
	{
		v = an / TAU + t * 0.05 + r * 0.25 * ( 1.0 + M );
		a = 0.75 + 0.25 * smoothstep( 0.0, 0.5, r );
	}
	else if( id == 29 ) // Gradient Blobs
	{
		float ws = 0.0, vs = 0.0;
		for( int i = 0; i < 5; i++ )
		{
			float fi = float( i ) + sd;
			vec2 c   = vec2( sin( t * 0.2 + fi * 2.4 ) * asp * 0.4, cos( t * 0.17 + fi * 1.9 ) * 0.35 );
			float g  = exp( -dot( p - c, p - c ) * ( 8.0 - B * 4.0 ) );
			ws += g;
			vs += g * float( i ) * 0.2;
		}
		v = vs / max( ws, 1e-3 ) + t * 0.01;
		a = 0.4 + 0.6 * min( ws, 1.0 );
	}
	// ===================== 3D SCENES
	else if( id == 30 ) // Synth Grid (chão + sol)
	{
		float hz = 0.02;
		if( p.y < hz )
		{
			float z  = 0.25 / ( hz - p.y );
			vec2 g   = vec2( p.x * z, z + t * 2.0 );
			vec2 fg  = abs( fract( g ) - 0.5 );
			float ln = min( fg.x, fg.y ) / ( z * 0.04 + 0.002 );
			float bump = spec( clamp( abs( p.x ) / asp * 2.0, 0.0, 1.0 ) ) * uEngR;
			a = ( glow( ln, 1.0 ) + bump * 0.2 ) * smoothstep( 40.0, 2.0, z );
			v = 0.6 + z * 0.01;
			w = glow( ln, 3.0 ) * 0.2 * smoothstep( 20.0, 2.0, z );
		}
		else
		{
			float sr  = 0.22 + B * 0.04;
			float d   = length( p - vec2( 0.0, 0.2 ) );
			float stripe = step( 0.3, fract( ( p.y - 0.05 ) * 25.0 - t * 0.5 ) ) + step( 0.25, p.y );
			a = smoothstep( sr, sr - 0.005, d ) * min( stripe, 1.0 ) + glow( d - sr, 15.0 ) * 0.4;
			v = p.y * 1.5 + 0.1;
			a += ( 1.0 - smoothstep( 0.0, 0.3, p.y ) ) * 0.15;
		}
	}
	else if( id == 31 ) // Orbs (raymarch)
	{
		vec3 ro = vec3( 0, 0, -3.0 ), rd = normalize( vec3( p, 1.4 ) );
		float tt = 0.0, d = 1.0;
		int steps = 32 + int( uDet * 32.0 );
		for( int i = 0; i < 64; i++ )
		{
			if( i >= steps ) break;
			vec3 q = ro + rd * tt;
			d = 1e3;
			for( int k = 0; k < 4; k++ )
			{
				float fk = float( k ) + sd;
				vec3 c   = vec3( sin( t * 0.5 + fk * 1.7 ) * 1.2, cos( t * 0.4 + fk * 2.3 ) * 0.7, sin( t * 0.3 + fk ) * 0.6 );
				float sr = 0.45 + 0.15 * h11( fk ) + B * 0.15;
				float di = length( q - c ) - sr;
				float h  = clamp( 0.5 + 0.5 * ( d - di ) / 0.5, 0.0, 1.0 );
				d        = mix( d, di, h ) - 0.5 * h * ( 1.0 - h ); // smooth union
			}
			if( d < 0.002 || tt > 8.0 ) break;
			tt += d;
		}
		if( d < 0.01 )
		{
			vec3 q   = ro + rd * tt;
			vec3 n   = normalize( q - vec3( 0.0 ) + 0.4 * vec3( sin( q.y * 3.0 ), cos( q.x * 3.0 ), sin( q.z * 3.0 ) ) );
			float df = max( dot( n, normalize( vec3( 0.5, 0.8, -0.6 ) ) ), 0.0 );
			float fr = pow( 1.0 - max( dot( n, -rd ), 0.0 ), 3.0 );
			v = dot( n, vec3( 0.3, 0.5, 0.2 ) ) + t * 0.02;
			a = 0.2 + df * 0.8 + fr * 0.5;
			w = pow( df, 30.0 ) * 0.5;
		}
		else
			a = 0.03;
	}
	else if( id == 32 ) // Cube Field (raymarch)
	{
		vec3 ro = vec3( 0.0, 0.0, t * 2.0 ), rd = normalize( vec3( p, 1.0 ) );
		rd.xy   = rot( t * 0.1 ) * rd.xy;
		float tt = 0.0, d = 1.0;
		int steps = 32 + int( uDet * 32.0 );
		vec3 cell = vec3( 0 );
		for( int i = 0; i < 64; i++ )
		{
			if( i >= steps ) break;
			vec3 q  = ro + rd * tt;
			cell    = floor( q / 2.0 );
			vec3 lq = mod( q, 2.0 ) - 1.0;
			lq.xy   = rot( t + h21( cell.xy + cell.z ) * 6.0 ) * lq.xy;
			vec3 bq = abs( lq ) - vec3( 0.25 + B * 0.1 );
			d = length( max( bq, 0.0 ) ) + min( max( bq.x, max( bq.y, bq.z ) ), 0.0 );
			if( d < 0.002 || tt > 30.0 ) break;
			tt += d * 0.8;
		}
		float fog = exp( -tt * 0.08 );
		v = h21( cell.xy + cell.z ) * 0.7 + t * 0.02;
		a = d < 0.01 ? fog * ( 0.5 + 0.5 * fog ) : 0.02;
		w = d < 0.01 ? pow( fog, 6.0 ) * 0.3 * ( 1.0 + K ) : 0.0;
	}
	else if( id == 33 ) // Warp Speed (estrelas)
	{
		for( int i = 0; i < 4; i++ )
		{
			float fi = float( i );
			float z  = fract( t * ( 0.15 + B * 0.25 ) + fi * 0.25 );
			float sc = mix( 20.0, 0.5, z );
			vec2 q   = p * sc + fi * 17.0 + so;
			vec2 c   = floor( q ), f = fract( q ) - 0.5;
			vec2 o   = h22( c ) - 0.5;
			float st = step( 0.75, h21( c + 3.0 ) );
			vec2 dir = normalize( p + 1e-4 );
			float d  = sdSeg( f, o * 0.6, o * 0.6 - dir * z * ( 0.3 + K * 0.6 ) );
			float g  = st * smoothstep( 0.0, 0.2, z ) * glow( d, 60.0 ) * smoothstep( 1.0, 0.8, z );
			a += g;
			v += g * h21( c );
			w += g * 0.4;
		}
		v = v / max( a, 1e-3 ) + t * 0.02;
		a = min( a, 1.5 );
	}
	// ===================== AUDIO (espectro)
	else if( id == 34 ) // Spectrum Bars (espelhado ao centro)
	{
		float x  = abs( p.x ) / ( asp * 0.5 );
		float n  = 24.0;
		float bi = floor( x * n );
		float s  = spec( ( bi + 0.5 ) / n );
		float hgt = 0.02 + s * 0.85;
		float e  = abs( fract( x * n ) - 0.5 );
		float y  = abs( p.y ) * 2.0;
		v = bi / n * 0.8 + y * 0.2;
		a = step( e, 0.38 ) * smoothstep( hgt, hgt - 0.01, y ) * ( 0.5 + 0.5 * y / max( hgt, 0.01 ) );
		w = step( e, 0.38 ) * glow( y - hgt, 80.0 ) * 0.4;
	}
	else if( id == 35 ) // Spectrum Ring
	{
		float x  = abs( an ) / PI;
		float s  = spec( x );
		float r0 = 0.16 + B * 0.04;
		float rr = r0 + s * 0.28;
		float d  = r - rr;
		v = x * 0.7 + t * 0.03;
		a = glow( d, 70.0 ) + smoothstep( rr, r0, r ) * step( r0, r ) * 0.35 + smoothstep( r0, r0 - 0.01, r ) * 0.15 * ( 1.0 + K * 3.0 );
		w = glow( d, 300.0 ) * 0.4;
	}
	else if( id == 36 ) // Spectrum Waves (linhas empilhadas)
	{
		float n = 14.0;
		for( int i = 0; i < 14; i++ )
		{
			float fi = float( i );
			float y0 = ( fi / ( n - 1.0 ) - 0.5 ) * 0.8;
			float x  = p.x / ( asp * 0.5 );
			float env = exp( -x * x * 3.0 );
			float s  = spec( clamp( abs( x ) + fi * 0.02, 0.0, 1.0 ) );
			float h  = env * ( s * 0.12 + 0.015 * vnoise( vec2( x * 12.0 + fi * 7.0, t * 2.0 + fi ) ) );
			float d  = p.y - y0 - h;
			float g  = glow( d, 250.0 );
			a += g;
			v += g * fi / n;
			w += glow( d, 900.0 ) * 0.3;
		}
		v = v / max( a, 1e-3 );
		a = min( a, 1.4 );
	}
	else if( id == 37 ) // Pulse Line (osciloscópio)
	{
		float x = p.x / ( asp * 0.5 );
		float y = 0.0;
		for( int k = 0; k < 8; k++ )
		{
			float fk = float( k );
			y += aSpec[ k * 3 ] * sin( x * ( 3.0 + fk * 4.0 ) + t * ( 2.0 + fk ) ) * 0.12 / ( 1.0 + fk * 0.3 );
		}
		y += 0.02 * sin( x * 5.0 + t );
		float d = p.y - y;
		v = x * 0.3 + 0.5 + t * 0.02;
		a = glow( d, 60.0 ) + glow( d, 15.0 ) * 0.3;
		w = glow( d, 400.0 ) * 0.6;
	}
	else // 38 LED VU (matriz)
	{
		float cols = 24.0, rows = 16.0;
		vec2 q = vec2( ( p.x / asp + 0.5 ) * cols, ( p.y + 0.5 ) * rows );
		vec2 c = floor( q ), f = fract( q ) - 0.5;
		float s  = spec( ( c.x + 0.5 ) / cols );
		float lit = step( c.y / rows, s * 0.98 );
		float led = smoothstep( 0.42, 0.32, max( abs( f.x ), abs( f.y ) ) );
		v = c.y / rows * 0.5;
		a = led * ( lit * 1.0 + 0.06 );
		w = led * lit * 0.1;
	}
	return vec3( v, max( a, 0.0 ), max( w, 0.0 ) );
}

// ------------------------------------------------------------ simetria
vec2 symmetry( vec2 p )
{
	int s = int( uSym );
	if( s == 1 ) p.x = abs( p.x );
	else if( s == 2 ) p.y = abs( p.y );
	else if( s == 3 ) p = abs( p );
	else if( s == 4 )
	{
		float n   = max( uSlices, 2.0 );
		float seg = TAU / n;
		float a   = mod( atan( p.y, p.x ), seg );
		a         = abs( a - seg * 0.5 );
		p         = vec2( cos( a ), sin( a ) ) * length( p );
	}
	return p;
}

vec3 blendCol( vec3 a, vec3 b, int mode, float k )
{
	vec3 r;
	if( mode == 0 ) r = b;                                    // Mix
	else if( mode == 1 ) r = a + b;                           // Add
	else if( mode == 2 ) r = 1.0 - ( 1.0 - a ) * ( 1.0 - b ); // Screen
	else if( mode == 3 ) r = a * b * 1.5;                     // Multiply
	else if( mode == 4 ) r = abs( a - b );                    // Difference
	else r = a * smoothstep( 0.05, 0.6, dot( b, vec3( 0.33 ) ) ); // Mask
	return mix( a, r, k );
}

vec3 scene( vec2 p )
{
	p = rot( uRotA ) * p;
	p = symmetry( p ) * uScaleK;
	vec3 lay[ 3 ];
	for( int L = 0; L < 3; L++ )
	{
		lay[ L ] = vec3( 0.0 );
		if( L == 1 && uFade >= 0.999 ) continue;
		if( L == 2 && uBlendOn < 0.5 ) continue;
		vec3 e   = engine( int( uLE[ L ] + 0.5 ), p, uT, uLS[ L ] );
		float sh = uPalShift + ( L == 2 ? 0.33 : 0.0 );
		lay[ L ] = palette( int( uLP[ L ] + 0.5 ), e.x + sh ) * e.y + vec3( e.z );
	}
	vec3 c = mix( lay[ 1 ], lay[ 0 ], uFade );
	if( uBlendOn > 0.5 ) c = blendCol( c, lay[ 2 ], int( BlendMode + 0.5 ), BlendAmt );
	return c;
}

// medidor de áudio (canto inferior esquerdo) para afinar ganho e sensibilidade
vec3 meter( vec2 uv, vec3 c )
{
	vec2 px = uv * resolution;
	vec2 o  = vec2( 0.015 * resolution.y ), sz = resolution.y * vec2( 0.42, 0.125 ); // escala com a resolução
	vec2 q  = ( px - o ) / sz;
	if( q.x < 0.0 || q.y < 0.0 || q.x > 1.0 || q.y > 1.0 ) return c;
	c = mix( c, vec3( 0.0 ), 0.7 );
	if( q.x < 0.62 ) // espectro
	{
		float x = q.x / 0.62;
		float s = aSpec[ int( x * 24.0 ) ];
		if( q.y < s && fract( x * 24.0 ) < 0.8 ) c = mix( vec3( 0.2, 0.9, 0.4 ), vec3( 1.0, 0.3, 0.2 ), q.y );
	}
	else
	{
		float x = ( q.x - 0.62 ) / 0.38;
		int k   = int( x * 7.0 );
		float vals[ 7 ] = float[ 7 ]( aBass, aMid, aHigh, aKick, aSnare, aHat, aDyn );
		vec3 cols[ 7 ]  = vec3[ 7 ]( vec3( 1, 0.3, 0.3 ), vec3( 1, 0.8, 0.2 ), vec3( 0.3, 0.7, 1 ), vec3( 1 ), vec3( 1, 1, 0.6 ), vec3( 0.6, 1, 1 ), vec3( 0.8, 0.4, 1 ) );
		if( fract( x * 7.0 ) < 0.75 && q.y < vals[ min( k, 6 ) ] ) c = cols[ min( k, 6 ) ];
	}
	return c;
}

void main()
{
	vec2 uv = i_uv;
	vec2 p  = ( uv - 0.5 ) * vec2( resolution.x / resolution.y, 1.0 );
	// um único ponto de chamada a scene() (o compilador expande tudo inline)
	int ns   = AntiAlias ? 4 : 1;
	float px = 0.5 / resolution.y;
	vec3 c   = vec3( 0.0 );
	for( int i = 0; i < 4; i++ )
	{
		if( i >= ns ) break;
		vec2 o = ns == 1 ? vec2( 0.0 ) : vec2( ( i & 1 ) == 0 ? -px : px, i < 2 ? -px : px );
		c += scene( p + o );
	}
	c /= float( ns );

	c *= uBright;
	c += vec3( uFlash );
	c = ( c - 0.5 ) * Contrast + 0.5;
	float g = dot( c, vec3( 0.299, 0.587, 0.114 ) );
	c = mix( vec3( g ), c, Saturation );
	vec2 vq = uv - 0.5;
	c *= 1.0 - Vignette * smoothstep( 0.3, 0.9, length( vq * vec2( 1.0, 0.8 ) ) * 1.3 );
	c = clamp( c, 0.0, 1.0 );
	if( uMeterOn > 0.5 ) c = meter( uv, c );
	fragColor = vec4( c, 1.0 );
}
)GLSL";
