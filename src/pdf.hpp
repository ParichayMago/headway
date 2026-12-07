#pragma once

#include <string>
#include <vector>

namespace headway::pdf {

// A small PDF writer using the Helvetica fonts every PDF reader has built
// in, so nothing needs embedding. Coordinates are in points from the top
// left corner of the page, with y increasing down the page.

enum class Font { Regular, Bold };

// Width of UTF-8 text in points. Characters outside the Windows Latin
// character set are printed as '?'.
double text_width(Font font, double size, const std::string& text);

struct Text {
    double x = 0;  // left end of the baseline
    double y = 0;
    Font font = Font::Regular;
    double size = 10;
    std::string text;
};

struct Line {
    double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    double width = 0.5;
    double gray = 0;  // 0 is black, 1 is white
};

struct Rect {
    double x = 0, y = 0, width = 0, height = 0;
    double gray = 0.9;  // filled, without an outline
};

// Each page draws its rectangles first, then its lines, then its text.
struct Page {
    std::vector<Rect> rects;
    std::vector<Line> lines;
    std::vector<Text> texts;
};

struct Document {
    double width = 0;
    double height = 0;
    std::string title;
    std::vector<Page> pages;
};

std::string write(const Document& document);

}  // namespace headway::pdf
