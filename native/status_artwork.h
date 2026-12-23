#pragma once
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <string>
#include "ui_text.h"

// Failure and recovery card. It has to appear when the graphics device is gone,
// so it is drawn in software, apart from the mirrored picture.
class StatusPainter {
    template<class T> using ComPtr=Microsoft::WRL::ComPtr<T>;
    static constexpr float RADIUS=16,PADDING=20,GAP=6;
    ComPtr<ID2D1Factory> factory;
    ComPtr<ID2D1DCRenderTarget> canvas;
    ComPtr<IDWriteFactory> writing;
    TextBlock title,reason,hint;
    float scale_=1,width_=0;
public:
    static int width_for(RECT phone,RECT work,float scale){
        // Stay inside a narrow phone and so clear of its external control rail.
        return std::min({int(300*scale),std::max(1,int(phone.right-phone.left-32*scale)),int(work.right-work.left)});
    }
    HRESULT measure(const std::wstring& heading,const std::wstring& body,const std::wstring& next,int width,float scale,int& height){
        HRESULT hr=S_OK;
        if(!writing&&FAILED(hr=DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(writing.GetAddressOf()))))return hr;
        scale_=scale;width_=float(width);
        const float room=width_-2*(width<240*scale?12:PADDING)*scale;
        if(FAILED(hr=create_text_block(writing.Get(),heading,16*scale,22*scale,DWRITE_FONT_WEIGHT_SEMI_BOLD,room,title)))return hr;
        if(FAILED(hr=create_text_block(writing.Get(),body,13*scale,18*scale,DWRITE_FONT_WEIGHT_NORMAL,room,reason)))return hr;
        if(FAILED(hr=create_text_block(writing.Get(),next,12*scale,16*scale,DWRITE_FONT_WEIGHT_NORMAL,room,hint)))return hr;
        float total=2*(PADDING-2)*scale+title.height;
        if(reason.layout)total+=GAP*scale+reason.height;
        if(hint.layout)total+=2*GAP*scale+hint.height;
        height=int(std::ceil(total));return S_OK;
    }
    HRESULT draw(HDC dc,int width,int height){
        HRESULT hr=S_OK;
        if(!factory&&FAILED(hr=D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf())))return hr;
        if(!canvas){
            const auto properties=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
            if(FAILED(hr=factory->CreateDCRenderTarget(&properties,&canvas)))return hr;
        }
        const RECT bounds{0,0,width,height};if(FAILED(hr=canvas->BindDC(dc,&bounds)))return hr;
        ComPtr<ID2D1SolidColorBrush> brush;if(FAILED(hr=canvas->CreateSolidColorBrush(D2D1::ColorF(0),&brush)))return hr;
        canvas->BeginDraw();canvas->Clear(D2D1::ColorF(0,0));
        canvas->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        const float radius=RADIUS*scale_;const D2D1_RECT_F card{0,0,float(width),float(height)};
        brush->SetColor(D2D1::ColorF(0x242424));canvas->FillRoundedRectangle(D2D1::RoundedRect(card,radius,radius),brush.Get());
        brush->SetColor(D2D1::ColorF(0xffffff,.12f));
        canvas->DrawRoundedRectangle(D2D1::RoundedRect({card.left+.5f,card.top+.5f,card.right-.5f,card.bottom-.5f},radius-.5f,radius-.5f),brush.Get());
        float y=std::round((PADDING-2)*scale_);
        auto text=[&](const TextBlock& block,UINT color,float before){
            if(!block.layout)return;
            y+=std::round(before*scale_);brush->SetColor(D2D1::ColorF(color));
            canvas->DrawTextLayout({std::round((width_-text_block_width(block))*.5f),y},block.layout.Get(),brush.Get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
            y+=block.height;
        };
        text(title,0xf0f0f0,0);text(reason,0xc8c8c8,GAP);text(hint,0x9c9c9c,2*GAP);
        hr=canvas->EndDraw();if(hr==D2DERR_RECREATE_TARGET)canvas.Reset();
        return hr;
    }
};
