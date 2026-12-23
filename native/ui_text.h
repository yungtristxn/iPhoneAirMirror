#pragma once
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <string>

struct TextBlock {
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    float height=0,min_width=0;
};
// Centered, wrapped text whose lines have similar lengths instead of a stray
// last word. Sizes are in the caller's units; an empty value stays empty.
inline HRESULT create_text_block(IDWriteFactory* writing,const std::wstring& value,float size,float line_height,
    DWRITE_FONT_WEIGHT weight,float width,TextBlock& out) {
    using Microsoft::WRL::ComPtr;
    out={};if(value.empty())return S_OK;
    ComPtr<IDWriteTextFormat> format;
    HRESULT hr=writing->CreateTextFormat(L"Segoe UI",nullptr,weight,DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",&format);
    if(FAILED(hr))return hr;
    hr=format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);if(FAILED(hr))return hr;
    hr=format->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM,line_height,std::round(line_height*.5f+size*.36f));
    if(FAILED(hr))return hr;
    width=std::max(1.0f,width);
    hr=writing->CreateTextLayout(value.c_str(),UINT32(value.size()),format.Get(),width,100000,&out.layout);
    if(FAILED(hr))return hr;
    hr=out.layout->DetermineMinWidth(&out.min_width);if(FAILED(hr))return hr;
    DWRITE_TEXT_METRICS metrics{};hr=out.layout->GetMetrics(&metrics);if(FAILED(hr))return hr;
    const UINT32 lines=metrics.lineCount;out.height=metrics.height;
    if(lines<2)return S_OK;
    float low=std::min(width,std::max(out.min_width,width*.5f)),high=width;
    for(int step=0;step<8;++step){
        const float middle=(low+high)*.5f;
        if(FAILED(hr=out.layout->SetMaxWidth(middle))||FAILED(hr=out.layout->GetMetrics(&metrics)))return hr;
        if(metrics.lineCount>lines)low=middle;else high=middle;
    }
    hr=out.layout->SetMaxWidth(std::ceil(high));if(FAILED(hr))return hr;
    hr=out.layout->GetMetrics(&metrics);if(FAILED(hr))return hr;
    out.height=metrics.height;return S_OK;
}
inline float text_block_width(const TextBlock& block){return block.layout?block.layout->GetMaxWidth():0;}
