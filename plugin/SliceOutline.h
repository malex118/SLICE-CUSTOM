#pragma once
#include <string>
#include <vector>
#include <mutex>
#include <FFGLSDK.h>

// Slice Outline: menggambar outline (dan fill opsional) sebuah slice 4 sudut
// di atas video input. Tiap sudut punya parameter X/Y sendiri.
// Untuk banyak slice: pasang plugin ini berkali-kali (satu instance per slice).
class SliceOutline : public CFFGLPlugin
{
public:
	SliceOutline();
	~SliceOutline();

	FFResult InitGL( const FFGLViewportStruct* vp ) override;
	FFResult ProcessOpenGL( ProcessOpenGLStruct* pGL ) override;
	FFResult DeInitGL() override;

	FFResult SetFloatParameter( unsigned int dwIndex, float value ) override;
	float GetFloatParameter( unsigned int index ) override;
	char* GetTextParameter( unsigned int index ) override;
	FFResult SetTextParameter( unsigned int index, const char* value ) override;

private:
	ffglex::FFGLShader shader;
	ffglex::FFGLScreenQuad quad;

	float corner[ 8 ]; // TLx TLy TRx TRy BRx BRy BLx BLy (0..1, origin kiri-bawah)
	float thickness;   // 0..1 -> 1..60 px
	float softness;    // 0..1 -> 0..10 px
	float colR, colG, colB;
	float lineAlpha;
	float fillAlpha;
	float showDots;
	float dotSize;     // 0..1 -> 4..60 px
	float showInput;
	float dashed;      // 0 = solid, >0 = dashed
	float showEdges;   // garis sisi penuh
	float style;       // 0 off, 1 L, 2 double L, 3 stepped, 4 square key, 5 custom image
	float cornerSize;  // 0..1 -> 20..600 px
	float cornerWidth; // 0..1 -> 2..40 px
	float invertImage;

	// gambar ornamen custom
	std::mutex imageMutex;
	std::string imagePath;
	std::vector< unsigned char > imagePixels;
	int imageW, imageH;
	bool imageDirty;
	GLuint ornTex;
	float imgAspect;
	bool hasImage;

	void LoadImageFile();
};
