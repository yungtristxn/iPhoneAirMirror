#pragma once

// One logical-DPI grid for painting, hit testing, tooltips and UI Automation.
namespace control_layout {
constexpr int rail_width=100, height=220, panel_top=10, panel_bottom=210;
constexpr int panel_left=10, panel_right=66, row_x=38, button_left=16, button_right=60;
// 40-DIP cells, 8 from the panel edge and 4 apart; Close sits behind a divider.
constexpr int cell_half=20, divider_y=154;
constexpr int row_center(int index){return index<3?38+index*44:182;}
constexpr int row_top(int index){return row_center(index)-22;}
constexpr int row_bottom(int index){return row_center(index)+22;}
constexpr int arrow_y=(panel_top+panel_bottom)/2, arrow_half_width=12, arrow_half_height=18;
constexpr int arrow_top=arrow_y-arrow_half_height, arrow_bottom=arrow_y+arrow_half_height;
// The volume flyout is one row, level with the speaker button.
constexpr int flyout_width=212, flyout_bottom=66, slider_y=row_center(0);
constexpr int slider_left=22, slider_right=146, slider_reach=14, slider_half_height=16;
}
