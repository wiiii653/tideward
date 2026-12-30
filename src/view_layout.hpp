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
    int hintX;
    int hintY;
    int hintWidth;
} chart{133, 25, 82, 28, 730, 210, 442, 360, 384, 408, 21, 29, 507, 300, 479, 180};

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
} characters{44, 112, 206, 350, 222, 480, 112};

inline constexpr struct {
    int x;
    int width;
    int height;
    int firstY;
    int secondY;
    int thirdY;
} result{320, 320, 35, 256, 301, 346};

inline constexpr struct {
    int x;
    int y;
    int width;
    int height;
    int pitch;
} boonChoice{246, 203, 468, 61, 70};

inline constexpr struct {
    int titleX;
    int chartX;
    int y;
    int titleWidth;
    int chartWidth;
} ending{61, 276, 417, 200, 250};

inline constexpr struct {
    int rowY;
    int rowPitch;
    int rowHeight;
} settings{130, 21, 20}, bindings{143, 24, 22};

inline constexpr struct {
    int x;
    int y;
    int width;
    int height;
    int retryX;
    int pausedY; // Boons take the usual place on the pause screen.
} saveStatus{512, 479, 424, 20, 755, 120};

} // namespace tideward::layout
