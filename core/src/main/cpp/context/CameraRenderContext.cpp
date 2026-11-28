/**
 *
 * Created by 公众号：OpenGLCamera2 on 2021/3/16.
 * https://github.com/githubhaohao/OpenGLCamera2
 * 最新文章首发于公众号：OpenGLCamera2，有疑问或者技术交流可以添加微信 OpenGLCamera2 ,领取视频教程, 拉你进技术交流群
 *
 * */

#include <GlesCameraRenderer.h>
#include <LogUtil.h>
#include <ConveyorBeltExample_1.h>
#include <BluelineChallengeExample.h>
#include "CameraRenderContext.h"

CameraRenderContext::CameraRenderContext(int renderType) :
		m_pRenderer(nullptr), m_currentExample(nullptr), m_previousExample(nullptr), m_inExampleMode(
		false)
{
	switch (renderType)
	{
		case GL_RENDER_TYPE:
			m_pRenderer = new GlesCameraRenderer();
			break;
		case CL_RENDER_TYPE:
			break;
		default:
			m_pRenderer = new GlesCameraRenderer();
	}

}

CameraRenderContext::~CameraRenderContext()
{
	if (m_pRenderer != NULL)
	{
		delete m_pRenderer;
		m_pRenderer = NULL;
	}

}

int CameraRenderContext::Init(int initType)
{
	return m_pRenderer->Init(initType);
}

int CameraRenderContext::UnInit()
{
	if(m_currentExample) {
		delete m_currentExample;
		m_currentExample = nullptr;
	}

	if(m_previousExample) {
		delete m_previousExample;
		m_previousExample = nullptr;
	}
	return m_pRenderer->UnInit();
}

void CameraRenderContext::UpdateFrame(int format, uint8_t *pBuffer, int width, int height)
{
	LOGCATE("CameraRenderContext::UpdateFrame format=%d, width=%d, height=%d, pData=%p",
			format, width, height, pBuffer);
	NativeImage nativeImage;
	nativeImage.format = format;
	nativeImage.width = width;
	nativeImage.height = height;
	nativeImage.ppPlane[0] = pBuffer;

	switch (format)
	{
		case IMAGE_FORMAT_NV12:
		case IMAGE_FORMAT_NV21:
			nativeImage.ppPlane[1] = nativeImage.ppPlane[0] + width * height;
			break;
		case IMAGE_FORMAT_I420:
			nativeImage.ppPlane[1] = nativeImage.ppPlane[0] + width * height;
			nativeImage.ppPlane[2] = nativeImage.ppPlane[1] + width * height / 4;
			break;
		default:
			break;
	}

	if(m_inExampleMode && m_currentExample) {
		m_currentExample->LoadImage(&nativeImage);
	} else {
		m_pRenderer->UpdateFrame(&nativeImage);
	}
}

void CameraRenderContext::SetTransform(float translateX, float translateY, float scaleX, float scaleY, int degree, int mirror)
{
	m_pRenderer->SetTransform(translateX, translateY, scaleX, scaleY, degree, mirror);

	m_transform.translateX = translateX;
	m_transform.translateY = translateY;
	m_transform.scaleX = scaleX;
	m_transform.scaleY = scaleY;
	m_transform.degree = degree;
	m_transform.mirror = mirror;
}

void CameraRenderContext::SetParam(int paramType, int param)
{
	LOGCATE("CameraRenderContext::SetParam paramType = %d, param = %d", paramType, param);
	switch (paramType)
	{
		case PARAM_SET_EXAMPLE:
			CreateExample(param);
			break;
		default:
			break;
	}

}

int CameraRenderContext::GetParam(int paramType)
{
	LOGCATE("CameraRenderContext::GetParam paramType = %d", paramType);
	switch (paramType)
	{
		case PARAM_SET_SHADER_INDEX:
			return m_pRenderer->GetShaderIndex();
		default:
			break;
	}
	return -1;
}

void CameraRenderContext::OnSurfaceCreated()
{
	m_pRenderer->OnSurfaceCreated();
}

void CameraRenderContext::OnSurfaceChanged(int width, int height)
{
	m_viewport = vec2(width, height);
	m_pRenderer->OnSurfaceChanged(width, height);
}

void CameraRenderContext::OnDrawFrame()
{
	if(m_inExampleMode) {
		if(m_previousExample) {
			m_previousExample->Destroy();
			delete m_previousExample;
			m_previousExample = nullptr;
		}

		if(m_currentExample) {
			m_currentExample->Init();
			m_currentExample->SetTransformMatrix(m_transform);
			m_currentExample->Draw(m_viewport.x, m_viewport.y);
		}

	}
	else {
		m_pRenderer->OnDrawFrame();
	}
}

void CameraRenderContext::LoadLut(int index, int format, int width, int height, uint8_t *pData)
{
	LOGCATE("CameraRenderContext::LoadLut index=%d, format=%d, width=%d, height=%d, pData=%p",
			index, format, width, height, pData);
	NativeImage nativeImage;
	nativeImage.format = format;
	nativeImage.width = width;
	nativeImage.height = height;
	nativeImage.ppPlane[0] = pData;

	switch (format)
	{
		case IMAGE_FORMAT_NV12:
		case IMAGE_FORMAT_NV21:
			nativeImage.ppPlane[1] = nativeImage.ppPlane[0] + width * height;
			break;
		case IMAGE_FORMAT_I420:
			nativeImage.ppPlane[1] = nativeImage.ppPlane[0] + width * height;
			nativeImage.ppPlane[2] = nativeImage.ppPlane[1] + width * height / 4;
			break;
		default:
			break;
	}

	m_pRenderer->LoadLut(index, &nativeImage);
}

void CameraRenderContext::LoadShader(int shaderIndex, char *pShaderStr, int strLen)
{
	LOGCATE("CameraRenderContext::LoadShader shaderIndex = %d, pShaderStr = %s, strLen = %d", shaderIndex, pShaderStr, strLen);

    if(m_inExampleMode) {
        m_inExampleMode = false;
		if(m_previousExample) {
			m_previousExample->Destroy();
			delete m_previousExample;
			m_previousExample = nullptr;
		}

		if(m_currentExample) {
			m_currentExample->Destroy();
			delete m_currentExample;
			m_currentExample = nullptr;
		}
    }
	m_pRenderer->LoadShader(shaderIndex, pShaderStr, strLen);

}

void CameraRenderContext::CreateExample(int exampleIndex) {
	LOGCATE("CameraRenderContext:CreateExample exampleIndex=%d", exampleIndex);
	m_previousExample = m_currentExample;
	switch (exampleIndex) {
		case SAMPLE_TYPE_KEY_CONVEYOR_BELT:
			m_currentExample = new ConveyorBeltExample_1();
			break;
		case SAMPLE_TYPE_KEY_BLUE_LINE_CHALLENGE:
			m_currentExample = new BluelineChallengeExample();
			break;
		default:
			m_currentExample = nullptr;
			break;
	}

	if(m_currentExample != nullptr) m_inExampleMode = true;
}



