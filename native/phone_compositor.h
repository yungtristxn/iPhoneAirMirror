#pragma once
#include <dcomp.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include "phone_shell.h"
#include "idle_artwork.h"

// Two small flip chains: GPU video and an infrequently redrawn native frame.
// No CPU readback of decoded pixels and no animation timer while idle.
struct PhoneCompositor {
    ComPtr<IDCompositionDevice> composition;
    ComPtr<IDCompositionTarget> target;
    ComPtr<IDCompositionVisual> root, picture,blackout;
    ComPtr<IDCompositionSurface> black_surface;
    ComPtr<IDCompositionRectangleClip> clip;
    ComPtr<IDXGISwapChain1> frame,video_surface;
    ComPtr<ID2D1Factory> drawing;
    ComPtr<IDWriteFactory> writing;
    UINT width=0,height=0;
    UINT video_width=1,video_height=1;
    uint64_t redraws=0;
    bool masked=false,video_attached=false;
    bool pending=false;double retry_at=0,present_seconds=0,present_max_seconds=0;uint64_t present_busy=0;
    HRESULT init(ID3D11Device* device,IDXGIFactory2* factory,HWND window,IDXGISwapChain1* video) {
        ComPtr<IDXGIDevice> dxgi;CHECK(device->QueryInterface(IID_PPV_ARGS(&dxgi)));
        CHECK(DCompositionCreateDevice(dxgi.Get(),IID_PPV_ARGS(&composition)));
        CHECK(composition->CreateTargetForHwnd(window,TRUE,&target));
        CHECK(composition->CreateVisual(&root));CHECK(composition->CreateVisual(&picture));
        CHECK(composition->CreateRectangleClip(&clip));
        DXGI_SWAP_CHAIN_DESC1 sc{};sc.Width=sc.Height=1;sc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
        sc.SampleDesc.Count=1;sc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sc.BufferCount=2;
        sc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;sc.Scaling=DXGI_SCALING_STRETCH;sc.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;
        CHECK(factory->CreateSwapChainForComposition(device,&sc,nullptr,&frame));
        video_surface=video;
        CHECK(root->SetContent(frame.Get()));CHECK(picture->SetClip(clip.Get()));
        CHECK(root->AddVisual(picture.Get(),TRUE,nullptr));CHECK(target->SetRoot(root.Get()));
        CHECK(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,drawing.GetAddressOf()));
        CHECK(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(writing.GetAddressOf())));
        CHECK(composition->CreateVisual(&blackout));CHECK(picture->AddVisual(blackout.Get(),TRUE,nullptr));
        CHECK(initialize_black(device));
        return S_OK;
    }
    HRESULT initialize_black(ID3D11Device* device,ID3D11Texture2D* synthetic_pixel=nullptr){
        // A constant 1x1 opaque surface covers the viewport independently of
        // either flip chain's readiness. The optional copy is intrinsic-test only.
        ComPtr<IDCompositionSurface> next;CHECK(composition->CreateSurface(1,1,DXGI_FORMAT_B8G8R8A8_UNORM,DXGI_ALPHA_MODE_PREMULTIPLIED,&next));
        ComPtr<IDXGISurface> surface;POINT offset{};CHECK(next->BeginDraw(nullptr,IID_PPV_ARGS(&surface),&offset));
        auto properties=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        ComPtr<ID2D1RenderTarget> canvas;HRESULT hr=drawing->CreateDxgiSurfaceRenderTarget(surface.Get(),&properties,&canvas);
        ComPtr<ID2D1SolidColorBrush> brush;
        if(SUCCEEDED(hr))hr=canvas->CreateSolidColorBrush(D2D1::ColorF(0x000000,1.0f),&brush);
        if(SUCCEEDED(hr)){
            canvas->BeginDraw();canvas->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
            canvas->FillRectangle(D2D1::RectF(float(offset.x),float(offset.y),float(offset.x+1),float(offset.y+1)),brush.Get());hr=canvas->EndDraw();
        }
        if(SUCCEEDED(hr)&&synthetic_pixel){
            D3D11_TEXTURE2D_DESC desc{};synthetic_pixel->GetDesc(&desc);
            if(desc.Width!=1||desc.Height!=1||desc.Format!=DXGI_FORMAT_B8G8R8A8_UNORM||desc.Usage!=D3D11_USAGE_STAGING)hr=E_INVALIDARG;
            else {ComPtr<ID3D11Texture2D> texture;hr=surface.As(&texture);if(SUCCEEDED(hr)){
                ComPtr<ID3D11DeviceContext> context;device->GetImmediateContext(&context);
                D3D11_BOX box{UINT(offset.x),UINT(offset.y),0,UINT(offset.x+1),UINT(offset.y+1),1};
                context->CopySubresourceRegion(synthetic_pixel,0,0,0,0,texture.Get(),0,&box);
            }}
        }
        HRESULT ended=next->EndDraw();CHECK(hr);CHECK(ended);black_surface=std::move(next);
        CHECK(blackout->SetContent(masked?black_surface.Get():nullptr));return S_OK;
    }
    HRESULT set_screen_visibility(bool blank,bool has_video,bool geometry=false){
        const bool attach=has_video&&!blank;
        if(masked==blank&&video_attached==attach&&!geometry)return S_OK;
        CHECK(picture->SetContent(attach?video_surface.Get():nullptr));CHECK(blackout->SetContent(blank?black_surface.Get():nullptr));
        CHECK(composition->Commit());masked=blank;video_attached=attach;return S_OK;
    }
    // Explicit diagnostic only: save the idle artwork, never a sender/video surface.
    HRESULT save_idle_artwork(IDXGISurface* surface,const wchar_t* path) {
        ComPtr<ID3D11Texture2D> texture;CHECK(surface->QueryInterface(IID_PPV_ARGS(&texture)));
        ComPtr<ID3D11Device> device;texture->GetDevice(&device);ComPtr<ID3D11DeviceContext> context;device->GetImmediateContext(&context);
        D3D11_TEXTURE2D_DESC desc{};texture->GetDesc(&desc);desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.BindFlags=0;desc.MiscFlags=0;
        ComPtr<ID3D11Texture2D> staging;CHECK(device->CreateTexture2D(&desc,nullptr,&staging));context->CopyResource(staging.Get(),texture.Get());
        ComPtr<IWICImagingFactory> factory;CHECK(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
        ComPtr<IWICStream> stream;CHECK(factory->CreateStream(&stream));CHECK(stream->InitializeFromFilename(path,GENERIC_WRITE));
        ComPtr<IWICBitmapEncoder> encoder;CHECK(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));CHECK(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
        ComPtr<IWICBitmapFrameEncode> bitmap;CHECK(encoder->CreateNewFrame(&bitmap,nullptr));CHECK(bitmap->Initialize(nullptr));CHECK(bitmap->SetSize(desc.Width,desc.Height));
        WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;CHECK(bitmap->SetPixelFormat(&format));
        // The surface is premultiplied, PNG is not.
        D3D11_MAPPED_SUBRESOURCE mapped{};CHECK(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped));
        ComPtr<IWICBitmap> pixels;HRESULT hr=factory->CreateBitmapFromMemory(desc.Width,desc.Height,GUID_WICPixelFormat32bppPBGRA,mapped.RowPitch,mapped.RowPitch*desc.Height,static_cast<BYTE*>(mapped.pData),&pixels);context->Unmap(staging.Get(),0);CHECK(hr);
        ComPtr<IWICBitmapSource> straight;CHECK(WICConvertBitmapSource(GUID_WICPixelFormat32bppBGRA,pixels.Get(),&straight));CHECK(bitmap->WriteSource(straight.Get(),nullptr));
        CHECK(bitmap->Commit());return encoder->Commit();
    }
    // A narrow metal edge around a black bezel, both outside the video rectangle.
    // Whole-pixel widths keep the straight sides sharp at every display scale.
    HRESULT draw_frame(ID2D1RenderTarget* canvas,ID2D1SolidColorBrush* brush,float w,float h,float radius,float rim,float s){
        const D2D1_GRADIENT_STOP stops[]={{0,D2D1::ColorF(0x9c9c9f)},{1,D2D1::ColorF(0x68686b)}};
        ComPtr<ID2D1GradientStopCollection> colors;CHECK(canvas->CreateGradientStopCollection(stops,ARRAYSIZE(stops),&colors));
        ComPtr<ID2D1LinearGradientBrush> metal;CHECK(canvas->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(0,0),D2D1::Point2F(0,h)),colors.Get(),&metal));
        const float edge=std::max(1.0f,std::round(1.5f*s));
        canvas->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(0,0,w,h),radius,radius),metal.Get());
        canvas->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(edge,edge,w-edge,h-edge),radius-edge,radius-edge),brush);
        // One short arc in the draggable corner, centered in the black bezel.
        const float grip=radius-(edge+rim)*.5f,cx=w-radius,cy=h-radius;
        const auto at=[&](float degrees){const float angle=degrees*3.14159265f/180;return D2D1::Point2F(cx+grip*std::cos(angle),cy+grip*std::sin(angle));};
        ComPtr<ID2D1PathGeometry> arc;CHECK(drawing->CreatePathGeometry(&arc));ComPtr<ID2D1GeometrySink> sink;CHECK(arc->Open(&sink));
        sink->BeginFigure(at(30),D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddArc(D2D1::ArcSegment(at(60),D2D1::SizeF(grip,grip),0,D2D1_SWEEP_DIRECTION_CLOCKWISE,D2D1_ARC_SIZE_SMALL));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);CHECK(sink->Close());
        ComPtr<ID2D1StrokeStyle> round;CHECK(drawing->CreateStrokeStyle(
            D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND),nullptr,0,&round));
        brush->SetColor(D2D1::ColorF(idle_colors::symbol));canvas->DrawGeometry(arc.Get(),brush,1.5f*s,round.Get());
        return S_OK;
    }
    HRESULT layout(PhoneShell& shell,const wchar_t* diagnostic_path=nullptr,ID3D11Texture2D* idle_readback=nullptr,float zoom=1) {
        const bool diagnostic=diagnostic_path||idle_readback;
        if(pending&&now_seconds()<retry_at&&!diagnostic&&!shell.screen_blank)return S_OK;
        if(diagnostic && shell.has_video)return E_INVALIDARG;
        RECT r{};GetClientRect(shell.window,&r);
        // Only the artwork exporter zooms, to draw a higher display scale.
        const UINT w=UINT(float(r.right)*zoom),h=UINT(float(r.bottom)*zoom);
        if(!w||!h||IsIconic(shell.window))return S_OK;
        // Bound composition allocations even for programmatically oversized windows.
        if(w>8192||h>8192||uint64_t(w)*h>16777216)return E_INVALIDARG;
        bool changed=w!=width||h!=height;
        if(!shell.chrome_dirty.exchange(false)&&!changed&&!diagnostic)return S_OK;
        float s=shell.dpi_scale()*zoom,rim=shell.fullscreen?0:float(PhoneShell::rim_pixels(s));
        float radius=shell.fullscreen?0:PhoneShell::corner_radius(w,h,s);
        video_width=UINT(std::max(1.0f,float(w)-2*rim));video_height=UINT(std::max(1.0f,float(h)-2*rim));
        CHECK(picture->SetOffsetX(rim));CHECK(picture->SetOffsetY(rim));
        CHECK(clip->SetLeft(0.0f));CHECK(clip->SetTop(0.0f));CHECK(clip->SetRight(float(video_width)));CHECK(clip->SetBottom(float(video_height)));
        float cr=std::max(0.0f,radius-rim);
        CHECK(clip->SetTopLeftRadiusX(cr));CHECK(clip->SetTopLeftRadiusY(cr));
        CHECK(clip->SetTopRightRadiusX(cr));CHECK(clip->SetTopRightRadiusY(cr));
        CHECK(clip->SetBottomLeftRadiusX(cr));CHECK(clip->SetBottomLeftRadiusY(cr));
        CHECK(clip->SetBottomRightRadiusX(cr));CHECK(clip->SetBottomRightRadiusY(cr));
        CHECK(blackout->SetTransform(D2D1::Matrix3x2F::Scale(float(video_width),float(video_height))));
        // Mask/geometry commits must not wait for a busy chrome Present.
        CHECK(set_screen_visibility(shell.screen_blank,shell.has_video,shell.screen_blank));
        if(changed){CHECK(frame->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0));width=w;height=h;}
        ComPtr<IDXGISurface> surface;CHECK(frame->GetBuffer(0,IID_PPV_ARGS(&surface)));
        auto properties=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        ComPtr<ID2D1RenderTarget> canvas;CHECK(drawing->CreateDxgiSurfaceRenderTarget(surface.Get(),&properties,&canvas));
        ComPtr<ID2D1SolidColorBrush> brush;CHECK(canvas->CreateSolidColorBrush(D2D1::ColorF(idle_colors::background),&brush));
        HRESULT idle_result=S_OK;
        canvas->BeginDraw();canvas->Clear(D2D1::ColorF(0,0));
        if(shell.fullscreen)canvas->FillRectangle(D2D1::RectF(0,0,float(w),float(h)),brush.Get());
        else CHECK(draw_frame(canvas.Get(),brush.Get(),float(w),float(h),radius,rim,s));
        if(!shell.has_video){
            brush->SetColor(D2D1::ColorF(idle_colors::background));
            auto screen=D2D1::RoundedRect(D2D1::RectF(rim,rim,float(w)-rim,float(h)-rim),cr,cr);
            canvas->FillRoundedRectangle(screen,brush.Get());
            // The graphics-independent error card owns recovery/failure text.
            if(shell.idle_artwork_visible())
                idle_result=draw_idle_artwork(canvas.Get(),writing.Get(),screen.rect,cr,s,shell.idle_state());
        }
        CHECK(canvas->EndDraw());CHECK(idle_result);if(diagnostic_path){CHECK(save_idle_artwork(surface.Get(),diagnostic_path));}
        if(idle_readback){
            // Private intrinsic-test target, restricted above to idle artwork.
            // Copy before flip; holding buffer0 across Present is not a snapshot.
            D3D11_TEXTURE2D_DESC desc{};idle_readback->GetDesc(&desc);
            if(desc.Width!=w||desc.Height!=h||desc.Format!=DXGI_FORMAT_B8G8R8A8_UNORM||desc.Usage!=D3D11_USAGE_STAGING)return E_INVALIDARG;
            ComPtr<ID3D11Texture2D> texture;CHECK(surface.As(&texture));ComPtr<ID3D11Device> device;texture->GetDevice(&device);
            ComPtr<ID3D11DeviceContext> context;device->GetImmediateContext(&context);context->CopyResource(idle_readback,texture.Get());
        }
        const double began=now_seconds();HRESULT present=frame->Present(0,DXGI_PRESENT_DO_NOT_WAIT);const double elapsed=now_seconds()-began;
        present_seconds+=elapsed;present_max_seconds=std::max(present_max_seconds,elapsed);
        if(present==DXGI_ERROR_WAS_STILL_DRAWING){pending=true;retry_at=now_seconds()+.005;++present_busy;shell.chrome_dirty=true;return S_OK;}
        CHECK(present);pending=false;CHECK(composition->Commit());++redraws;return S_OK;
    }
};
