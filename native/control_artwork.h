#pragma once
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cwchar>
#include "ui_icons.h"
#include "control_layout.h"
using Microsoft::WRL::ComPtr;

struct ControlArtwork {
    float scale=1,rail_x=0,flyout_x=0,volume=1,arrow_x=0;
    int width=0,height=0,hot=-1,pressed=-1,focus=-1;
    bool popup=false,fullscreen=false,muted=false,collapsed=false,arrow_left=false,dark=false;
    bool operator==(const ControlArtwork& other) const {
        return scale==other.scale&&rail_x==other.rail_x&&flyout_x==other.flyout_x&&volume==other.volume&&arrow_x==other.arrow_x
            &&width==other.width&&height==other.height&&hot==other.hot&&pressed==other.pressed&&focus==other.focus
            &&popup==other.popup&&fullscreen==other.fullscreen&&muted==other.muted&&collapsed==other.collapsed&&arrow_left==other.arrow_left
            &&dark==other.dark;
    }
};
// The controls follow the Windows app theme. The phone itself is always black.
struct ControlColors {
    UINT surface,border,ink,secondary,hover,pressed,accent,danger,danger_fill,danger_pressed,track,muted_track,thumb,divider;
    float border_alpha;
};
constexpr ControlColors LIGHT_CONTROLS{0xf9f9f9,0x000000,0x2b2b2b,0x5f5f5f,0xebebeb,0xe0e0e0,0x2868d8,
    0xb82d40,0xfbe5e7,0xf5d3d7,0xd6d6d6,0x8f8f8f,0xffffff,0xdedede,.09f};
constexpr ControlColors DARK_CONTROLS{0x242424,0xffffff,0xf0f0f0,0xa8a8a8,0x363636,0x2f2f2f,0x82b4ff,
    0xff9aa5,0x4a2a2e,0x3d2226,0x545454,0x8f8f8f,0x454545,0x3d3d3d,.12f};

// Only the small control surface is CPU-backed. Video remains on the GPU.
// Standard Windows glyphs use recommended 20/16-DIP sizes and one common grid.
class ControlPainter {
    ComPtr<ID2D1Factory> factory;
    ComPtr<ID2D1DCRenderTarget> canvas;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<IDWriteFactory> writing;
    ComPtr<IDWriteTextFormat> text,icons,closes,chevrons;
    float scale_=1;

    void color(UINT rgb,float alpha=1) { brush->SetColor(D2D1::ColorF(rgb,alpha)); }
    // Straight edges land on whole pixels at every display scale.
    float snap(float value) const {return std::round(value*scale_)/scale_;}
    D2D1_RECT_F snap(D2D1_RECT_F r) const {return {snap(r.left),snap(r.top),snap(r.right),snap(r.bottom)};}
    void fill(D2D1_RECT_F rect,float radius){canvas->FillRoundedRectangle(D2D1::RoundedRect(rect,radius,radius),brush.Get());}
    void outline(D2D1_RECT_F r,float radius,float width){
        const float inset=width*.5f;
        canvas->DrawRoundedRectangle(D2D1::RoundedRect({r.left+inset,r.top+inset,r.right-inset,r.bottom-inset},radius-inset,radius-inset),brush.Get(),width);
    }
    void shadow(D2D1_RECT_F r,float radius,float reach) {
        for(int i=6;i>0;--i){
            const float grow=i*reach/6;color(0x000000,.018f);
            fill({r.left-grow,r.top-grow+1.5f,r.right+grow,r.bottom+grow+1.5f},radius+grow);
        }
    }
    void panel(D2D1_RECT_F rect,float radius,const ControlColors& c) {
        color(c.surface);fill(rect,radius);
        color(c.border,c.border_alpha);outline(rect,radius,1/scale_);
    }
    static wchar_t glyph(int index,const ControlArtwork& a) {
        if(index==0)return a.muted||a.volume<=0?L'\xe74f':a.volume<.34f?L'\xe993':a.volume<.67f?L'\xe994':L'\xe995';
        return index==1?L'\xe799':index==2?(a.fullscreen?L'\xe73f':L'\xe740'):L'\xe8bb';
    }

public:
    HRESULT draw(HDC dc,const ControlArtwork& a) {
        using namespace control_layout;
#define PAINT_TRY(call) do{HRESULT result=(call);if(FAILED(result))return result;}while(0)
        if(!factory)PAINT_TRY(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        if(!writing)PAINT_TRY(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(writing.GetAddressOf())));
        if(!text){
            PAINT_TRY(writing->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_MEDIUM,
                DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,12,L"en-us",&text));
            text->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            text->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            text->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            // Centers the digits, not their line box, on the slider.
            text->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM,20,14.2f);
        }
        if(!icons)PAINT_TRY(create_ui_icon_format(writing.Get(),20,&icons));
        // This cross is centered in both icon fonts; it fills its box, so it is set smaller.
        if(!closes)PAINT_TRY(create_ui_icon_format(writing.Get(),14,&closes));
        if(!chevrons)PAINT_TRY(create_ui_icon_format(writing.Get(),12,&chevrons));
        if(!canvas){
            auto properties=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
            PAINT_TRY(factory->CreateDCRenderTarget(&properties,&canvas));
        }
        RECT bounds{0,0,a.width,a.height};PAINT_TRY(canvas->BindDC(dc,&bounds));
        if(!brush)PAINT_TRY(canvas->CreateSolidColorBrush(D2D1::ColorF(0xffffff),&brush));
        const ControlColors& c=a.dark?DARK_CONTROLS:LIGHT_CONTROLS;scale_=a.scale;
        canvas->BeginDraw();canvas->SetTransform(D2D1::Matrix3x2F::Scale(a.scale,a.scale));
        canvas->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        canvas->Clear(D2D1::ColorF(0,0));
        const bool show_arrow=!a.collapsed||a.hot==4||a.focus==4,show_flyout=a.popup&&!a.collapsed;
        const auto rail=snap(D2D1::RectF(a.rail_x+panel_left,float(panel_top),a.rail_x+panel_right,float(panel_bottom)));
        const auto flyout=snap(D2D1::RectF(a.flyout_x,float(panel_top),a.flyout_x+flyout_width,float(flyout_bottom)));
        // This acts on the whole rail; do not attach it to the sound button.
        const auto tab=snap(D2D1::RectF(a.arrow_x-10,float(arrow_y-16),a.arrow_x+10,float(arrow_y+16)));
        if(a.collapsed){
            // Invisible hover target is retained after the rail collapses.
            color(0,1.0f/255);canvas->FillRectangle(D2D1::RectF(a.arrow_x-arrow_half_width,float(panel_top),a.arrow_x+arrow_half_width,float(panel_bottom)),brush.Get());
        }
        // Neighbouring panels never darken each other.
        if(show_flyout)shadow(flyout,18,8);
        if(!a.collapsed)shadow(rail,18,8);
        if(show_arrow)shadow(tab,10,5);
        if(show_flyout){
            // An invisible bridge keeps the flyout open on the way to the slider.
            const float speaker=a.rail_x+row_x,middle=a.flyout_x+flyout_width*.5f;
            color(0,1.0f/255);
            canvas->FillRectangle(D2D1::RectF(std::min(speaker,middle),float(row_top(0)),std::max(speaker,middle),float(row_bottom(0))),brush.Get());
            panel(flyout,18,c);
            const float y=float(slider_y),left=snap(a.flyout_x+slider_left),right=snap(a.flyout_x+slider_right),thumb=left+a.volume*(right-left);
            const float top=snap(y-2),bottom=snap(y+2);
            const UINT active=a.muted?c.muted_track:c.accent;
            color(c.track);fill({left-2,top,right+2,bottom},2);
            color(active);fill({left-2,top,std::max(left+2,thumb),bottom},2);
            color(0x000000,a.dark?.35f:.16f);canvas->FillEllipse(D2D1::Ellipse(D2D1::Point2F(thumb,y+.75f),8.75f,8.75f),brush.Get());
            color(c.thumb);canvas->FillEllipse(D2D1::Ellipse(D2D1::Point2F(thumb,y),8,8),brush.Get());
            color(active);canvas->FillEllipse(D2D1::Ellipse(D2D1::Point2F(thumb,y),4,4),brush.Get());
            wchar_t value[12];swprintf_s(value,L"%d%%",int(std::round(a.volume*100)));
            color(a.muted?c.secondary:c.ink);
            canvas->DrawText(value,UINT32(wcslen(value)),text.Get(),D2D1::RectF(a.flyout_x+slider_right+8,y-10,a.flyout_x+flyout_width-18,y+10),brush.Get());
            if(a.focus==5){color(c.accent);outline(snap(D2D1::RectF(left-slider_reach,y-slider_half_height,right+slider_reach,y+slider_half_height)),10,2);}
        }
        if(!a.collapsed){
            panel(rail,18,c);
            for(int i=0;i<4;++i){
                const float x=a.rail_x+row_x,y=float(row_center(i));
                const bool open=i==0&&a.popup,danger=i==3&&a.hot==3;
                const auto cell=snap(D2D1::RectF(x-cell_half,y-cell_half,x+cell_half,y+cell_half));
                if(a.hot==i||a.pressed==i||open){
                    color(danger?(a.pressed==3?c.danger_pressed:c.danger_fill):a.pressed==i?c.pressed:c.hover);fill(cell,10);
                }
                if(a.focus==i){color(c.accent);outline(cell,10,2);}
                color(danger?c.danger:c.ink);
                const wchar_t symbol=glyph(i,a);
                canvas->DrawText(&symbol,1,i==3?closes.Get():icons.Get(),D2D1::RectF(x-12,y-12,x+12,y+12),brush.Get());
            }
            const float line=snap(float(divider_y))+.5f/a.scale;
            color(c.divider);canvas->DrawLine(D2D1::Point2F(a.rail_x+26,line),D2D1::Point2F(a.rail_x+50,line),brush.Get(),1/a.scale);
        }
        if(show_arrow){
            const float y=float(arrow_y);
            panel(tab,10,c);
            if(a.pressed==4||(!a.collapsed&&a.hot==4)){color(a.pressed==4?c.pressed:c.hover);fill(tab,10);}
            if(a.focus==4){color(c.accent);outline(tab,10,2);}
            color(a.hot==4||a.focus==4?c.ink:c.secondary);
            const wchar_t symbol=a.arrow_left?L'\xe76b':L'\xe76c';
            canvas->DrawText(&symbol,1,chevrons.Get(),D2D1::RectF(a.arrow_x-10,y-10,a.arrow_x+10,y+10),brush.Get());
        }
        HRESULT result=canvas->EndDraw();
        if(result==D2DERR_RECREATE_TARGET){brush.Reset();canvas.Reset();}
        return result;
#undef PAINT_TRY
    }
};
