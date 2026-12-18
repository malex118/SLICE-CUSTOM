#include "SliceOutline.h"
#include <cstring>
#include <cstdlib>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#include "stb_image.h"
using namespace ffglex;

enum ParamType : FFUInt32
{
	PT_TLX, PT_TLY,
	PT_TRX, PT_TRY,
	PT_BRX, PT_BRY,
	PT_BLX, PT_BLY,
	PT_THICK,
	PT_SOFT,
	PT_RED, PT_GREEN, PT_BLUE,
	PT_ALPHA,
	PT_FILL,
	PT_DOTS,
	PT_DOTSIZE,
	PT_SHOWINPUT,
	PT_DASH,
	PT_EDGES,
	PT_STYLE,
	PT_CSIZE,
	PT_CWIDTH,
	PT_IMAGE,
	PT_INVERT,
	PT_COUNT
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< SliceOutline >,
	"SLOT",                         // ID unik, maks 4 karakter
	"Slice Outline",                // Nama plugin
	2, 1,                           // versi API
	1, 0,                           // versi plugin
	FF_EFFECT,
	"Outline slice 4 sudut, tiap sudut bisa diatur sendiri",
	"Slice Outline"
);

static const char _vertexShaderCode[] = R"(#version 410 core
uniform vec2 MaxUV;

layout( location = 0 ) in vec4 vPosition;
layout( location = 1 ) in vec2 vUV;

out vec2 uv;      // untuk sampling texture input
out vec2 uvNorm;  // 0..1 penuh, untuk geometri

void main()
{
	gl_Position = vPosition;
	uvNorm = vUV;
	uv = vUV * MaxUV;
}
)";

static const char _fragmentShaderCode[] = R"(#version 410 core
uniform sampler2D InputTexture;
uniform vec2  Res;
uniform vec2  C0;
uniform vec2  C1;
uniform vec2  C2;
uniform vec2  C3;
uniform float Thick;
uniform float Soft;
uniform vec3  LineColor;
uniform float LineAlpha;
uniform float FillAlpha;
uniform float ShowDots;
uniform float DotSize;
uniform float ShowInput;
uniform float Dashed;
uniform float ShowEdges;
uniform int   Style;
uniform float CSize;
uniform float CWidth;
uniform sampler2D OrnTex;
uniform float HasImage;
uniform float ImgAspect;

in vec2 uv;
in vec2 uvNorm;
out vec4 fragColor;

float segDist( vec2 p, vec2 a, vec2 b, out float along )
{
	vec2 pa = p - a;
	vec2 ba = b - a;
	float h = clamp( dot( pa, ba ) / max( dot( ba, ba ), 1e-6 ), 0.0, 1.0 );
	along = h * length( ba );
	return length( pa - ba * h );
}

float cross2( vec2 a, vec2 b ) { return a.x * b.y - a.y * b.x; }

bool inTri( vec2 p, vec2 a, vec2 b, vec2 c )
{
	float d1 = cross2( b - a, p - a );
	float d2 = cross2( c - b, p - b );
	float d3 = cross2( a - c, p - c );
	bool neg = ( d1 < 0.0 ) || ( d2 < 0.0 ) || ( d3 < 0.0 );
	bool pos = ( d1 > 0.0 ) || ( d2 > 0.0 ) || ( d3 > 0.0 );
	return !( neg && pos );
}

// cakupan kotak (anti-alias 1px)
float box( vec2 st, vec2 lo, vec2 hi )
{
	float x = smoothstep( lo.x - 0.5, lo.x + 0.5, st.x ) * ( 1.0 - smoothstep( hi.x - 0.5, hi.x + 0.5, st.x ) );
	float y = smoothstep( lo.y - 0.5, lo.y + 0.5, st.y ) * ( 1.0 - smoothstep( hi.y - 0.5, hi.y + 0.5, st.y ) );
	return x * y;
}

// huruf L dengan offset o dari sudut, panjang len, tebal w
float Lshape( vec2 st, float o, float len, float w )
{
	return max( box( st, vec2( o ), vec2( len, o + w ) ),
	            box( st, vec2( o ), vec2( o + w, len ) ) );
}

float circ( vec2 st, vec2 c, float r )
{
	return 1.0 - smoothstep( r - 0.5, r + 0.5, length( st - c ) );
}

// ornamen di koordinat sudut: st.x searah sisi ke sudut berikutnya (px),
// st.y searah sisi ke sudut sebelumnya (px). Mengikuti sudut slice.
float ornament( vec2 st )
{
	float S = CSize;
	float w = CWidth;
	if( Style == 1 )
		return Lshape( st, 0.0, S, w );
	if( Style == 2 )
		return max( Lshape( st, 0.0, S, w ), Lshape( st, 2.0 * w, S * 0.6, w ) );
	if( Style == 3 )
		return max( Lshape( st, 0.0, S, w ),
		       max( Lshape( st, 2.0 * w, S * 0.72, w ), Lshape( st, 4.0 * w, S * 0.44, w ) ) );
	if( Style == 4 )
	{
		float m = Lshape( st, 0.0, S, w );
		m = max( m, box( st, vec2( 2.0 * w ), vec2( 4.0 * w ) ) );
		m = max( m, circ( st, vec2( S * 0.5, 2.5 * w ), w * 0.6 ) );
		m = max( m, circ( st, vec2( 2.5 * w, S * 0.5 ), w * 0.6 ) );
		m = max( m, Lshape( st, 5.0 * w, S * 0.3, w * 0.6 ) );
		return m;
	}
	if( Style == 5 && HasImage > 0.5 )
	{
		vec2 t = vec2( st.x / S, st.y / ( S * ImgAspect ) );
		if( t.x < 0.0 || t.y < 0.0 || t.x > 1.0 || t.y > 1.0 )
			return 0.0;
		return texture( OrnTex, t ).a;
	}
	return 0.0;
}

void main()
{
	vec4 base = vec4( 0.0 );
	if( ShowInput > 0.5 )
		base = texture( InputTexture, uv ); // premultiplied

	vec2 p  = uvNorm * Res;
	vec2 a0 = C0 * Res;
	vec2 a1 = C1 * Res;
	vec2 a2 = C2 * Res;
	vec2 a3 = C3 * Res;

	// jarak ke sisi terdekat
	float t0, t1, t2, t3;
	float d0 = segDist( p, a0, a1, t0 );
	float d1 = segDist( p, a1, a2, t1 );
	float d2 = segDist( p, a2, a3, t2 );
	float d3 = segDist( p, a3, a0, t3 );
	float d = d0; float t = t0;
	if( d1 < d ) { d = d1; t = t1; }
	if( d2 < d ) { d = d2; t = t2; }
	if( d3 < d ) { d = d3; t = t3; }

	float halfW = Thick * 0.5;
	float line = ( 1.0 - smoothstep( halfW - Soft, halfW + Soft + 0.5, d ) ) * ShowEdges;

	if( Dashed > 0.5 )
	{
		float period = max( Thick * 4.0, 12.0 );
		float m = mod( t, period );
		line *= step( m, period * 0.55 );
	}

	// fill
	float fill = 0.0;
	if( FillAlpha > 0.0 )
		fill = ( inTri( p, a0, a1, a2 ) || inTri( p, a0, a2, a3 ) ) ? 1.0 : 0.0;

	// ornamen sudut
	float orn = 0.0;
	if( Style > 0 )
	{
		vec2 cs[4] = vec2[4]( a0, a1, a2, a3 );
		for( int i = 0; i < 4; i++ )
		{
			vec2 c  = cs[ i ];
			vec2 e1 = normalize( cs[ ( i + 1 ) % 4 ] - c );
			vec2 e2 = normalize( cs[ ( i + 3 ) % 4 ] - c );
			float det = cross2( e1, e2 );
			if( abs( det ) < 0.02 )
				continue;
			vec2 q  = p - c;
			vec2 st = vec2( cross2( q, e2 ), cross2( e1, q ) ) / det;
			orn = max( orn, ornament( st ) );
		}
	}

	// titik sudut
	float dots = 0.0;
	if( ShowDots > 0.5 )
	{
		float r = DotSize * 0.5;
		float dd = min( min( length( p - a0 ), length( p - a1 ) ), min( length( p - a2 ), length( p - a3 ) ) );
		dots = 1.0 - smoothstep( r - 1.0, r + 1.0, dd );
	}

	// komposit (premultiplied, over)
	float fa = fill * FillAlpha;
	vec4 outc = base;
	outc = vec4( LineColor * fa, fa ) + outc * ( 1.0 - fa );

	float la = line * LineAlpha;
	outc = vec4( LineColor * la, la ) + outc * ( 1.0 - la );

	float oa = orn * LineAlpha;
	outc = vec4( LineColor * oa, oa ) + outc * ( 1.0 - oa );

	// titik sudut pertama (TL) putih agar urutan sudut terbaca
	vec3 dotCol = LineColor;
	float dTL = length( p - a0 );
	if( dTL < DotSize * 0.5 + 1.0 ) dotCol = vec3( 1.0 );
	float da = dots * max( LineAlpha, 0.0 );
	outc = vec4( dotCol * da, da ) + outc * ( 1.0 - da );

	fragColor = clamp( outc, 0.0, 1.0 );
}
)";

SliceOutline::SliceOutline() :
	thickness( 0.1f ), softness( 0.1f ),
	colR( 1.0f ), colG( 1.0f ), colB( 1.0f ),
	lineAlpha( 1.0f ), fillAlpha( 0.0f ),
	showDots( 1.0f ), dotSize( 0.2f ),
	showInput( 1.0f ), dashed( 0.0f ),
	showEdges( 1.0f ), style( 0.0f ), cornerSize( 0.2f ), cornerWidth( 0.1f ), invertImage( 0.0f ),
	imageW( 0 ), imageH( 0 ), imageDirty( false ), ornTex( 0 ), imgAspect( 1.0f ), hasImage( false )
{
	// default: persegi di tengah (80% layar)
	corner[ 0 ] = 0.1f; corner[ 1 ] = 0.9f; // TL
	corner[ 2 ] = 0.9f; corner[ 3 ] = 0.9f; // TR
	corner[ 4 ] = 0.9f; corner[ 5 ] = 0.1f; // BR
	corner[ 6 ] = 0.1f; corner[ 7 ] = 0.1f; // BL

	SetMinInputs( 1 );
	SetMaxInputs( 1 );

	SetParamInfof( PT_TLX, "TL X", FF_TYPE_STANDARD );
	SetParamInfof( PT_TLY, "TL Y", FF_TYPE_STANDARD );
	SetParamInfof( PT_TRX, "TR X", FF_TYPE_STANDARD );
	SetParamInfof( PT_TRY, "TR Y", FF_TYPE_STANDARD );
	SetParamInfof( PT_BRX, "BR X", FF_TYPE_STANDARD );
	SetParamInfof( PT_BRY, "BR Y", FF_TYPE_STANDARD );
	SetParamInfof( PT_BLX, "BL X", FF_TYPE_STANDARD );
	SetParamInfof( PT_BLY, "BL Y", FF_TYPE_STANDARD );
	SetParamInfof( PT_THICK, "Thickness", FF_TYPE_STANDARD );
	SetParamInfof( PT_SOFT, "Softness", FF_TYPE_STANDARD );
	SetParamInfof( PT_RED, "Red", FF_TYPE_RED );
	SetParamInfof( PT_GREEN, "Green", FF_TYPE_GREEN );
	SetParamInfof( PT_BLUE, "Blue", FF_TYPE_BLUE );
	SetParamInfof( PT_ALPHA, "Line Opacity", FF_TYPE_STANDARD );
	SetParamInfof( PT_FILL, "Fill Opacity", FF_TYPE_STANDARD );
	SetParamInfof( PT_DOTS, "Corner Dots", FF_TYPE_BOOLEAN );
	SetParamInfof( PT_DOTSIZE, "Dot Size", FF_TYPE_STANDARD );
	SetParamInfof( PT_SHOWINPUT, "Show Input", FF_TYPE_BOOLEAN );
	SetParamInfof( PT_DASH, "Dashed", FF_TYPE_BOOLEAN );
	SetParamInfof( PT_EDGES, "Show Edges", FF_TYPE_BOOLEAN );
	SetOptionParamInfo( PT_STYLE, "Corner Style", 6, 0.0f );
	SetParamElementInfo( PT_STYLE, 0, "Off", 0.0f );
	SetParamElementInfo( PT_STYLE, 1, "L Bracket", 1.0f );
	SetParamElementInfo( PT_STYLE, 2, "Double L", 2.0f );
	SetParamElementInfo( PT_STYLE, 3, "Stepped", 3.0f );
	SetParamElementInfo( PT_STYLE, 4, "Square Key", 4.0f );
	SetParamElementInfo( PT_STYLE, 5, "Custom Image", 5.0f );
	SetParamInfof( PT_CSIZE, "Corner Size", FF_TYPE_STANDARD );
	SetParamInfof( PT_CWIDTH, "Corner Line Width", FF_TYPE_STANDARD );
	SetFileParamInfo( PT_IMAGE, "Corner Image", { "png", "jpg", "jpeg", "bmp", "tga" }, "" );
	SetParamInfof( PT_INVERT, "Invert Image", FF_TYPE_BOOLEAN );
}

SliceOutline::~SliceOutline()
{
}

FFResult SliceOutline::InitGL( const FFGLViewportStruct* vp )
{
	if( !shader.Compile( _vertexShaderCode, _fragmentShaderCode ) )
	{
		DeInitGL();
		return FF_FAIL;
	}
	if( !quad.Initialise() )
	{
		DeInitGL();
		return FF_FAIL;
	}
	return CFFGLPlugin::InitGL( vp );
}

FFResult SliceOutline::ProcessOpenGL( ProcessOpenGLStruct* pGL )
{
	if( pGL->numInputTextures < 1 || pGL->inputTextures[ 0 ] == NULL )
		return FF_FAIL;

	ScopedShaderBinding shaderBinding( shader.GetGLID() );
	ScopedSamplerActivation activateSampler( 0 );
	Scoped2DTextureBinding textureBinding( pGL->inputTextures[ 0 ]->Handle );

	shader.Set( "InputTexture", 0 );

	// ornamen custom (texture unit 1)
	{
		std::lock_guard< std::mutex > lock( imageMutex );
		if( imageDirty )
		{
			if( ornTex == 0 )
				glGenTextures( 1, &ornTex );
			if( !imagePixels.empty() )
			{
				ScopedSamplerActivation activateOrn( 1 );
				Scoped2DTextureBinding bindOrn( ornTex );
				glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
				glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
				glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
				glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
				glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );
				glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, imageW, imageH, 0, GL_RGBA, GL_UNSIGNED_BYTE, imagePixels.data() );
				imgAspect = (float)imageH / (float)imageW;
				hasImage  = true;
			}
			else
				hasImage = false;
			imageDirty = false;
		}
	}
	ScopedSamplerActivation activateOrnSampler( 1 );
	Scoped2DTextureBinding bindOrnTexture( ornTex );
	shader.Set( "OrnTex", 1 );
	shader.Set( "HasImage", hasImage ? 1.0f : 0.0f );
	shader.Set( "ImgAspect", imgAspect );
	shader.Set( "ShowEdges", showEdges );
	shader.Set( "Style", (int)( style + 0.5f ) );
	shader.Set( "CSize", 20.0f + cornerSize * 580.0f );
	shader.Set( "CWidth", 2.0f + cornerWidth * 38.0f );

	FFGLTexCoords maxCoords = GetMaxGLTexCoords( *pGL->inputTextures[ 0 ] );
	shader.Set( "MaxUV", maxCoords.s, maxCoords.t );

	shader.Set( "Res", (float)currentViewport.width, (float)currentViewport.height );
	shader.Set( "C0", corner[ 0 ], corner[ 1 ] );
	shader.Set( "C1", corner[ 2 ], corner[ 3 ] );
	shader.Set( "C2", corner[ 4 ], corner[ 5 ] );
	shader.Set( "C3", corner[ 6 ], corner[ 7 ] );
	shader.Set( "Thick", 1.0f + thickness * 59.0f );
	shader.Set( "Soft", softness * 10.0f );
	shader.Set( "LineColor", colR, colG, colB );
	shader.Set( "LineAlpha", lineAlpha );
	shader.Set( "FillAlpha", fillAlpha );
	shader.Set( "ShowDots", showDots );
	shader.Set( "DotSize", 4.0f + dotSize * 56.0f );
	shader.Set( "ShowInput", showInput );
	shader.Set( "Dashed", dashed );

	quad.Draw();
	return FF_SUCCESS;
}

FFResult SliceOutline::DeInitGL()
{
	shader.FreeGLResources();
	quad.Release();
	if( ornTex != 0 )
	{
		glDeleteTextures( 1, &ornTex );
		ornTex = 0;
	}
	imageDirty = true; // upload ulang bila GL di-init lagi
	return FF_SUCCESS;
}

FFResult SliceOutline::SetFloatParameter( unsigned int i, float v )
{
	if( i <= PT_BLY )
	{
		corner[ i ] = v;
		return FF_SUCCESS;
	}
	switch( i )
	{
	case PT_THICK: thickness = v; break;
	case PT_SOFT: softness = v; break;
	case PT_RED: colR = v; break;
	case PT_GREEN: colG = v; break;
	case PT_BLUE: colB = v; break;
	case PT_ALPHA: lineAlpha = v; break;
	case PT_FILL: fillAlpha = v; break;
	case PT_DOTS: showDots = v; break;
	case PT_DOTSIZE: dotSize = v; break;
	case PT_SHOWINPUT: showInput = v; break;
	case PT_DASH: dashed = v; break;
	case PT_EDGES: showEdges = v; break;
	case PT_STYLE: style = v; break;
	case PT_CSIZE: cornerSize = v; break;
	case PT_CWIDTH: cornerWidth = v; break;
	case PT_INVERT:
		invertImage = v;
		LoadImageFile();
		break;
	default: return FF_FAIL;
	}
	return FF_SUCCESS;
}

float SliceOutline::GetFloatParameter( unsigned int i )
{
	if( i <= PT_BLY )
		return corner[ i ];
	switch( i )
	{
	case PT_THICK: return thickness;
	case PT_SOFT: return softness;
	case PT_RED: return colR;
	case PT_GREEN: return colG;
	case PT_BLUE: return colB;
	case PT_ALPHA: return lineAlpha;
	case PT_FILL: return fillAlpha;
	case PT_DOTS: return showDots;
	case PT_DOTSIZE: return dotSize;
	case PT_SHOWINPUT: return showInput;
	case PT_DASH: return dashed;
	case PT_EDGES: return showEdges;
	case PT_STYLE: return style;
	case PT_CSIZE: return cornerSize;
	case PT_CWIDTH: return cornerWidth;
	case PT_INVERT: return invertImage;
	}
	return 0.0f;
}

// ---- gambar ornamen custom ----

static std::string CleanPath( const char* in )
{
	std::string s = in ? in : "";
	if( s.compare( 0, 8, "file:///" ) == 0 )
		s = s.substr( 8 );
	else if( s.compare( 0, 7, "file://" ) == 0 )
		s = s.substr( 7 );
	std::string out;
	for( size_t i = 0; i < s.size(); i++ )
	{
		if( s[ i ] == '%' && i + 2 < s.size() + 0 && isxdigit( (unsigned char)s[ i + 1 ] ) && isxdigit( (unsigned char)s[ i + 2 ] ) )
		{
			out += (char)strtol( s.substr( i + 1, 2 ).c_str(), nullptr, 16 );
			i += 2;
		}
		else
			out += s[ i ];
	}
	return out;
}

FFResult SliceOutline::SetTextParameter( unsigned int index, const char* value )
{
	if( index != PT_IMAGE )
		return FF_FAIL;
	{
		std::lock_guard< std::mutex > lock( imageMutex );
		imagePath = value ? value : "";
	}
	LoadImageFile();
	return FF_SUCCESS;
}

char* SliceOutline::GetTextParameter( unsigned int index )
{
	if( index == PT_IMAGE )
		return (char*)imagePath.c_str();
	return (char*)FF_FAIL;
}

// Baca gambar -> mask di channel alpha.
// PNG transparan: pakai alpha. Gambar tanpa alpha (hitam di putih): pakai 1 - luminance.
void SliceOutline::LoadImageFile()
{
	std::lock_guard< std::mutex > lock( imageMutex );
	imagePixels.clear();
	imageDirty = true;
	if( imagePath.empty() )
		return;

	int w = 0, h = 0, n = 0;
	unsigned char* data = stbi_load( CleanPath( imagePath.c_str() ).c_str(), &w, &h, &n, 4 );
	if( !data )
		return;

	bool hasAlpha = false;
	for( int i = 0; i < w * h; i++ )
		if( data[ i * 4 + 3 ] < 250 )
		{
			hasAlpha = true;
			break;
		}

	imagePixels.resize( (size_t)w * h * 4 );
	for( int i = 0; i < w * h; i++ )
	{
		float r = data[ i * 4 ] / 255.0f, g = data[ i * 4 + 1 ] / 255.0f, b = data[ i * 4 + 2 ] / 255.0f;
		float a = data[ i * 4 + 3 ] / 255.0f;
		float luma = 0.299f * r + 0.587f * g + 0.114f * b;
		float mask = hasAlpha ? a : ( 1.0f - luma );
		if( invertImage > 0.5f )
			mask = hasAlpha ? ( a * ( 1.0f - luma ) ) : luma;
		unsigned char m = (unsigned char)( mask < 0.0f ? 0 : ( mask > 1.0f ? 255 : mask * 255.0f ) );
		imagePixels[ i * 4 ]     = 255;
		imagePixels[ i * 4 + 1 ] = 255;
		imagePixels[ i * 4 + 2 ] = 255;
		imagePixels[ i * 4 + 3 ] = m;
	}
	imageW = w;
	imageH = h;
	stbi_image_free( data );
}
