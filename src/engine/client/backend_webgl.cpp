/* AnnoeuLan Edition, browser version: the drawing part of the graphics backend with WebGL 2.
   The rest (textures, window) is in backend_sdl.cpp.

   A call from the program to the browser is expensive. So the vertices of a whole picture are
   sent at once, successive quads with the same state are one draw call, and a state is only
   set when it changes. */
#include <base/detect.h>

#if defined(CONF_PLATFORM_WEB)
#include "SDL.h"
#include <GLES3/gl3.h>
#include <emscripten/html5.h>

#include <base/tl/threading.h>

#include "graphics_threaded.h"
#include "backend_sdl.h"

typedef CCommandBuffer::CVertex CVertex;

enum
{
	PROG_COLOR=0, // no texture
	PROG_TEX2D,
	PROG_ALPHA, // the letters
	PROG_TEX3D, // the tiles of the maps
	NUM_PROGS,

	MAX_VERTICES=80000, // more than a command buffer can hold
};

static struct CProgram
{
	GLuint m_Program;
	GLint m_Map;
	GLint m_Bias;
	float m_aMap[4];
	float m_LodBias;
} s_aPrograms[NUM_PROGS];

static CVertex *s_pVertices = 0;
static GLuint s_VertexBuffer = 0;

// what the browser already knows
static struct CKnown
{
	int m_Program;
	int m_Clip;
	int m_aClip[4];
	int m_Blend;
	GLenum m_BlendSrc;
	GLenum m_BlendDst;
} s_Known;

static const char *s_pVertexShader =
	"#version 300 es\n"
	"layout(location=0) in vec2 aPos;"
	"layout(location=1) in vec3 aTex;"
	"layout(location=2) in vec4 aColor;"
	"uniform vec4 uMap;"
	"out vec4 vColor;"
	"out highp vec3 vTex;"
	"void main() { gl_Position = vec4(aPos*uMap.xy+uMap.zw, 0.0, 1.0); vColor = aColor; vTex = aTex; }";

// a pixel without alpha isn't drawn, as with the alpha test of the desktop version
static const char *s_apFragmentShaders[NUM_PROGS] = {
	"void main() { oColor = vColor; if(oColor.a <= 0.0) discard; }",
	"uniform sampler2D uTex; uniform float uBias;"
	"void main() { oColor = texture(uTex, vTex.xy, uBias)*vColor; if(oColor.a <= 0.0) discard; }",
	"uniform sampler2D uTex; uniform float uBias;"
	"void main() { oColor = vec4(vColor.rgb, vColor.a*texture(uTex, vTex.xy, uBias).a); if(oColor.a <= 0.0) discard; }",
	"uniform highp sampler3D uTex;"
	"void main() { oColor = texture(uTex, vTex)*vColor; if(oColor.a <= 0.0) discard; }"};

static GLuint CompileShader(GLenum Type, const char *pHead, const char *pSource)
{
	const char *apSource[2] = {pHead, pSource};
	const GLuint Shader = glCreateShader(Type);
	glShaderSource(Shader, 2, apSource, 0);
	glCompileShader(Shader);
	GLint Ok = 0;
	glGetShaderiv(Shader, GL_COMPILE_STATUS, &Ok);
	if(!Ok)
	{
		char aLog[512] = {0};
		glGetShaderInfoLog(Shader, sizeof(aLog), 0, aLog);
		dbg_msg("render", "shader: %s", aLog);
	}
	return Shader;
}

void CCommandProcessorFragment_OpenGL::WebInit()
{
	const GLuint Vertex = CompileShader(GL_VERTEX_SHADER, s_pVertexShader, "\n");
	for(int i = 0; i < NUM_PROGS; i++)
	{
		CProgram *p = &s_aPrograms[i];
		const GLuint Fragment = CompileShader(GL_FRAGMENT_SHADER,
			"#version 300 es\nprecision mediump float; in vec4 vColor; in highp vec3 vTex; out vec4 oColor;", s_apFragmentShaders[i]);
		p->m_Program = glCreateProgram();
		glAttachShader(p->m_Program, Vertex);
		glAttachShader(p->m_Program, Fragment);
		glLinkProgram(p->m_Program);
		GLint Ok = 0;
		glGetProgramiv(p->m_Program, GL_LINK_STATUS, &Ok);
		if(!Ok)
			dbg_msg("render", "the program %d of the graphics card doesn't work", i);
		p->m_Map = glGetUniformLocation(p->m_Program, "uMap");
		p->m_Bias = glGetUniformLocation(p->m_Program, "uBias");
		mem_zero(p->m_aMap, sizeof(p->m_aMap));
		p->m_LodBias = 0.0f;
		glUseProgram(p->m_Program);
		if(i != PROG_COLOR)
			glUniform1i(glGetUniformLocation(p->m_Program, "uTex"), i == PROG_TEX3D ? 1 : 0);
	}

	s_pVertices = (CVertex *)mem_alloc(MAX_VERTICES*sizeof(CVertex), 16);

	GLuint Array, Index;
	glGenVertexArrays(1, &Array);
	glBindVertexArray(Array);
	glGenBuffers(1, &s_VertexBuffer);
	glBindBuffer(GL_ARRAY_BUFFER, s_VertexBuffer);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(CVertex), (void *)0);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(CVertex), (void *)(2*sizeof(float)));
	glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(CVertex), (void *)(5*sizeof(float)));
	for(int i = 0; i < 3; i++)
		glEnableVertexAttribArray(i);

	// a quad is two triangles
	const int NumQuads = MAX_VERTICES/4;
	unsigned *pIndices = (unsigned *)mem_alloc(NumQuads*6*sizeof(unsigned), 4);
	for(int i = 0; i < NumQuads; i++)
	{
		static const int s_aCorners[6] = {0, 1, 2, 0, 2, 3};
		for(int k = 0; k < 6; k++)
			pIndices[i*6+k] = i*4+s_aCorners[k];
	}
	glGenBuffers(1, &Index);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, Index);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, NumQuads*6*sizeof(unsigned), pIndices, GL_STATIC_DRAW);
	mem_free(pIndices);

	glDisable(GL_CULL_FACE);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_BLEND);
	glDisable(GL_SCISSOR_TEST);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	mem_zero(&s_Known, sizeof(s_Known));
	s_Known.m_Program = -1;
}

static bool SameState(const CCommandBuffer::CState &a, const CCommandBuffer::CState &b)
{
	return a.m_Texture == b.m_Texture && a.m_BlendMode == b.m_BlendMode && a.m_Dimension == b.m_Dimension &&
		a.m_TextureArrayIndex == b.m_TextureArrayIndex && a.m_WrapModeU == b.m_WrapModeU && a.m_WrapModeV == b.m_WrapModeV &&
		a.m_ScreenTL.x == b.m_ScreenTL.x && a.m_ScreenTL.y == b.m_ScreenTL.y &&
		a.m_ScreenBR.x == b.m_ScreenBR.x && a.m_ScreenBR.y == b.m_ScreenBR.y &&
		a.m_ClipEnable == b.m_ClipEnable && (!a.m_ClipEnable ||
		(a.m_ClipX == b.m_ClipX && a.m_ClipY == b.m_ClipY && a.m_ClipW == b.m_ClipW && a.m_ClipH == b.m_ClipH));
}

void CCommandProcessorFragment_OpenGL::WebUploadVertices(CCommandBuffer *pBuffer)
{
	int Num = 0;
	CCommandBuffer::CRenderCommand *pLast = 0; // the draw call which can still grow
	for(CCommandBuffer::CCommand *pBase = pBuffer->Head(); pBase; pBase = pBase->m_pNext)
	{
		if(pBase->m_Cmd != CCommandBuffer::CMD_RENDER)
		{
			pLast = 0;
			continue;
		}
		CCommandBuffer::CRenderCommand *pCommand = static_cast<CCommandBuffer::CRenderCommand *>(pBase);
		const bool Quads = pCommand->m_PrimType == CCommandBuffer::PRIMTYPE_QUADS;
		const int Count = pCommand->m_PrimCount*(Quads ? 4 : 2);
		if(Quads)
			Num = (Num+3)&~3; // the indices start with a whole quad
		if(Num+Count > MAX_VERTICES)
		{
			pCommand->m_PrimCount = 0;
			continue;
		}
		mem_copy(s_pVertices+Num, pCommand->m_pVertices, Count*sizeof(CVertex));
		if(Quads && pLast && SameState(pLast->m_State, pCommand->m_State))
		{
			pLast->m_PrimCount += pCommand->m_PrimCount;
			pCommand->m_PrimCount = 0;
		}
		else
		{
			// from now on the place in the array
			pCommand->m_pVertices = (CVertex *)(uintptr_t)Num;
			pLast = Quads ? pCommand : 0;
		}
		Num += Count;
	}
	if(Num)
		glBufferData(GL_ARRAY_BUFFER, Num*sizeof(CVertex), s_pVertices, GL_STREAM_DRAW);
}

void CCommandProcessorFragment_OpenGL::SetState(const CCommandBuffer::CState &State)
{
	// clip
	if(s_Known.m_Clip != (State.m_ClipEnable ? 1 : 0))
	{
		s_Known.m_Clip = State.m_ClipEnable ? 1 : 0;
		if(State.m_ClipEnable)
			glEnable(GL_SCISSOR_TEST);
		else
			glDisable(GL_SCISSOR_TEST);
	}
	if(State.m_ClipEnable)
	{
		const int aClip[4] = {State.m_ClipX, State.m_ClipY, State.m_ClipW, State.m_ClipH};
		if(mem_comp(aClip, s_Known.m_aClip, sizeof(aClip)) != 0)
		{
			mem_copy(s_Known.m_aClip, aClip, sizeof(aClip));
			glScissor(aClip[0], aClip[1], aClip[2], aClip[3]);
		}
	}

	// texture
	int Program = PROG_COLOR;
	GLenum BlendSrc = GL_ONE;
	float LodBias = 0.0f;
	if(State.m_Texture >= 0 && State.m_Texture < CCommandBuffer::MAX_TEXTURES)
	{
		CTexture *pTexture = &m_aTextures[State.m_Texture];
		if(State.m_Dimension == 2 && pTexture->m_State&CTexture::STATE_TEX2D)
		{
			Program = pTexture->m_Format == CCommandBuffer::TEXFORMAT_ALPHA ? PROG_ALPHA : PROG_TEX2D;
			LodBias = pTexture->m_LodBias;
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, pTexture->m_Tex2D);
			const int WrapU = State.m_WrapModeU == IGraphics::WRAP_CLAMP ? GL_CLAMP_TO_EDGE : GL_REPEAT;
			const int WrapV = State.m_WrapModeV == IGraphics::WRAP_CLAMP ? GL_CLAMP_TO_EDGE : GL_REPEAT;
			if(pTexture->m_WrapU != WrapU)
			{
				pTexture->m_WrapU = WrapU;
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, WrapU);
			}
			if(pTexture->m_WrapV != WrapV)
			{
				pTexture->m_WrapV = WrapV;
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, WrapV);
			}
		}
		else if(State.m_Dimension == 3 && pTexture->m_State&CTexture::STATE_TEX3D)
		{
			Program = PROG_TEX3D;
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_3D, pTexture->m_Tex3D[State.m_TextureArrayIndex]);
			glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_REPEAT);
			glActiveTexture(GL_TEXTURE0); // for the creation of textures
		}
		else
			dbg_msg("render", "invalid texture %d %d %d\n", State.m_Texture, State.m_Dimension, pTexture->m_State);

		BlendSrc = pTexture->m_Format == CCommandBuffer::TEXFORMAT_RGBA ? GL_ONE : GL_SRC_ALPHA;
	}

	// blend
	const int Blend = State.m_BlendMode != CCommandBuffer::BLEND_NONE;
	if(s_Known.m_Blend != Blend)
	{
		s_Known.m_Blend = Blend;
		if(Blend)
			glEnable(GL_BLEND);
		else
			glDisable(GL_BLEND);
	}
	const GLenum BlendDst = State.m_BlendMode == CCommandBuffer::BLEND_ADDITIVE ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA;
	if(Blend && (s_Known.m_BlendSrc != BlendSrc || s_Known.m_BlendDst != BlendDst))
	{
		s_Known.m_BlendSrc = BlendSrc;
		s_Known.m_BlendDst = BlendDst;
		glBlendFunc(BlendSrc, BlendDst);
	}

	// program and screen mapping
	CProgram *pProgram = &s_aPrograms[Program];
	if(s_Known.m_Program != Program)
	{
		s_Known.m_Program = Program;
		glUseProgram(pProgram->m_Program);
	}
	const float w = State.m_ScreenBR.x-State.m_ScreenTL.x;
	const float h = State.m_ScreenBR.y-State.m_ScreenTL.y;
	const float aMap[4] = {2.0f/w, -2.0f/h, -(State.m_ScreenBR.x+State.m_ScreenTL.x)/w, (State.m_ScreenBR.y+State.m_ScreenTL.y)/h};
	if(mem_comp(aMap, pProgram->m_aMap, sizeof(aMap)) != 0)
	{
		mem_copy(pProgram->m_aMap, aMap, sizeof(aMap));
		glUniform4fv(pProgram->m_Map, 1, aMap);
	}
	if((Program == PROG_TEX2D || Program == PROG_ALPHA) && pProgram->m_LodBias != LodBias)
	{
		pProgram->m_LodBias = LodBias;
		glUniform1f(pProgram->m_Bias, LodBias);
	}
}

void CCommandProcessorFragment_OpenGL::Cmd_Clear(const CCommandBuffer::CClearCommand *pCommand)
{
	glClearColor(pCommand->m_Color.r, pCommand->m_Color.g, pCommand->m_Color.b, 0.0f);
	glClear(GL_COLOR_BUFFER_BIT);
}

void CCommandProcessorFragment_OpenGL::Cmd_Render(const CCommandBuffer::CRenderCommand *pCommand)
{
	if(!pCommand->m_PrimCount)
		return; // drawn with the one before
	SetState(pCommand->m_State);
	const int First = (int)(uintptr_t)pCommand->m_pVertices;
	if(pCommand->m_PrimType == CCommandBuffer::PRIMTYPE_QUADS)
		glDrawElements(GL_TRIANGLES, pCommand->m_PrimCount*6, GL_UNSIGNED_INT, (void *)(uintptr_t)(First/4*6*sizeof(unsigned)));
	else
		glDrawArrays(GL_LINES, First, pCommand->m_PrimCount*2);
}

void CCommandProcessorFragment_OpenGL::Cmd_Screenshot(const CCommandBuffer::CScreenshotCommand *pCommand)
{
	// nothing is stored on the PC of the player
	pCommand->m_pImage->m_pData = 0;
}

bool CCommandProcessorFragment_OpenGL::WebResize(int *pWidth, int *pHeight)
{
	double Width = 0, Height = 0;
	int OldWidth = 0, OldHeight = 0;
	emscripten_get_element_css_size("#canvas", &Width, &Height);
	const double Ratio = emscripten_get_device_pixel_ratio();
	const int w = max(320, (int)(Width*Ratio+0.5)), h = max(200, (int)(Height*Ratio+0.5));
	emscripten_get_canvas_element_size("#canvas", &OldWidth, &OldHeight);
	if(w != OldWidth || h != OldHeight)
		emscripten_set_canvas_element_size("#canvas", w, h);
	else if(*pWidth == w && *pHeight == h)
		return false;
	*pWidth = w;
	*pHeight = h;
	glViewport(0, 0, w, h);
	return true;
}
#endif
