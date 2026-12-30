#pragma once

namespace tideward::layout {

inline constexpr struct {
    int tabWidth;
    int tabX;
    int tabY;
    int tabHeight;
    int buttonX;
    int buttonWidth;
    int crossY;
    int bladeY;
    int coatY;
    int fortifyY;
    int gearHeight;
    int fortifyHeight;
    int techniqueY;
} chart{133, 25, 82, 28, 730, 210, 442, 360, 384, 408, 21, 29, 515};

inline constexpr struct {
    int menuY;
    int menuPitch;
} title{280, 40};

inline constexpr struct {
    int x;
    int y;
    int width;
    int height;
    int pitch;
    int backY;
    int backWidth;
} characters{44, 114, 206, 298, 222, 480, 112};

inline constexpr struct {
    int rowY;
    int rowPitch;
    int rowHeight;
} settings{143, 23, 22}, bindings{143, 24, 22};

inline constexpr struct {
    int x;
    int y;
    int width;
    int height;
    int retryX;
} saveStatus{512, 472, 424, 20, 755};

} // namespace tideward::layout
