#pragma once
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <iterator>
#include "ui_icons.h"
#include "ui_text.h"

namespace idle_colors {
constexpr UINT background=0x080808,primary=0xe6e6e6,secondary=0xa3a3a3,symbol=0x8c8c8c;
}

// A quiet waiting state, not an onboarding page. The mirrored image always
// replaces it completely. There is no animation timer or idle polling.
// Icon, title and hint form one centered block that follows the window size.
inline HRESULT draw_idle_artwork(ID2D1RenderTarget* canvas,IDWriteFactory* writing,
    D2D1_RECT_F viewport,float corner,float scale,int state) {
    using Microsoft::WRL::ComPtr;
    struct Screen {wchar_t icon,substitute;const wchar_t *title,*hint;};
    // No-break spaces keep the name the user looks for on one line.
    static constexpr Screen screens[]={
        {L'\xe703',0,L"Ready to mirror",L"On your iPhone, open Screen\u00a0Mirroring and choose iPhone\u00a0Air\u00a0Mirror."},
        {L'\xe703',0,L"Connecting…",L""},
        {L'\xf384',L'\xe774',L"No network",L"Connect this PC to the same network as your iPhone."},
        {L'\xe7ba',0,L"AirPlay is in use",L"Close the other AirPlay receiver on this\u00a0PC."},
        {L'\xe895',0,L"Not visible",L"Your iPhone can't find this\u00a0PC. Retrying…"}};
    const Screen& screen=screens[state>=0&&state<int(std::size(screens))?state:0];
    const float w=viewport.right-viewport.left,h=viewport.bottom-viewport.top;
    ComPtr<ID2D1SolidColorBrush> brush;
    HRESULT hr=canvas->CreateSolidColorBrush(D2D1::ColorF(idle_colors::background),&brush);
    if(FAILED(hr))return hr;
    canvas->FillRoundedRectangle(D2D1::RoundedRect(viewport,corner,corner),brush.Get());
    canvas->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    constexpr float ICON=32,ICON_GAP=14,TITLE_LINE=28,HINT_GAP=6,HINT_LINE=20,TEXT_WIDTH=280;
    const float room_w=std::max(1.0f,w-24*scale),room_h=std::max(1.0f,h-24*scale);
    const float roomy=std::min(w,h)/(640*scale),narrow=w/(200*scale);
    float unit=scale*(narrow<1?std::max(narrow,.85f):std::clamp(roomy,1.0f,1.6f)),height=0;
    TextBlock title,hint;
    for(int attempt=0;attempt<3;++attempt){
        const float width=std::min(room_w,TEXT_WIDTH*unit);
        hr=create_text_block(writing,screen.title,20*unit,TITLE_LINE*unit,DWRITE_FONT_WEIGHT_SEMI_BOLD,width,title);if(FAILED(hr))return hr;
        hr=create_text_block(writing,screen.hint,14*unit,HINT_LINE*unit,DWRITE_FONT_WEIGHT_NORMAL,width,hint);if(FAILED(hr))return hr;
        height=(ICON+ICON_GAP)*unit+title.height+(hint.layout?HINT_GAP*unit+hint.height:0);
        // Very small windows shrink the whole block; words never break.
        const float fit=std::min(room_w/std::max(title.min_width,hint.min_width),room_h/height);
        if(fit>=1)break;
        unit*=fit*.98f;
    }
    const float center=(viewport.left+viewport.right)*.5f;
    // Reserving a two-line hint keeps icon and title still between states.
    const float usual=(ICON+ICON_GAP+TITLE_LINE+HINT_GAP+2*HINT_LINE)*unit;
    float y=std::round((viewport.top+viewport.bottom-std::min(room_h,std::max(height,usual)))*.5f);
    ComPtr<IDWriteTextFormat> symbol;wchar_t icon=screen.icon;
    hr=create_ui_icon_format(writing,ICON*unit,&symbol,&icon,screen.substitute);if(FAILED(hr))return hr;
    brush->SetColor(D2D1::ColorF(idle_colors::symbol));
    // The warning triangle sits left of the middle of its box in both icon fonts.
    const float middle=center+(icon==L'\xe7ba'?unit:0);
    canvas->DrawText(&icon,1,symbol.Get(),{middle-ICON*unit,y,middle+ICON*unit,y+ICON*unit},brush.Get());
    y+=std::round((ICON+ICON_GAP)*unit);
    auto text=[&](const TextBlock& block,UINT color){
        if(!block.layout)return;
        brush->SetColor(D2D1::ColorF(color));
        canvas->DrawTextLayout({std::round(center-text_block_width(block)*.5f),y},block.layout.Get(),brush.Get());
        y+=std::round(block.height+HINT_GAP*unit);
    };
    text(title,idle_colors::primary);text(hint,idle_colors::secondary);
    return S_OK;
}
