#include "pdf.hpp"

#include <cstdio>

namespace headway::pdf {

namespace {

// Advance widths in thousandths of an em for characters 32 to 126, from
// Adobe's metrics for the standard Helvetica fonts.
constexpr short helvetica[95] = {
    278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278,   // space to /
    556, 556, 556, 556, 556, 556, 556, 556, 556, 556, 278, 278, 584, 584, 584, 556,   // 0 to ?
    1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778,  // @ to O
    667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278, 278, 278, 469, 556,   // P to _
    333, 556, 556, 500, 556, 556, 278, 556, 556, 222, 222, 500, 222, 833, 556, 556,   // ` to o
    556, 556, 333, 500, 278, 556, 500, 722, 500, 500, 500, 334, 260, 334, 584,        // p to ~
};

constexpr short helvetica_bold[95] = {
    278, 333, 474, 556, 556, 889, 722, 238, 333, 333, 389, 584, 278, 333, 278, 278,  // space to /
    556, 556, 556, 556, 556, 556, 556, 556, 556, 556, 333, 333, 584, 584, 584, 611,  // 0 to ?
    975, 722, 722, 722, 722, 667, 611, 778, 722, 278, 556, 722, 611, 833, 722, 778,  // @ to O
    667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 333, 278, 333, 584, 556,  // P to _
    333, 556, 611, 556, 611, 556, 333, 611, 611, 278, 278, 556, 278, 889, 611, 611,  // ` to o
    611, 611, 389, 556, 333, 611, 556, 778, 556, 556, 500, 389, 280, 389, 584,       // p to ~
};

// Converts UTF-8 to the Windows Latin (WinAnsi) bytes the fonts are set up for.
std::string to_win_ansi(const std::string& text) {
    std::string out;
    for (std::size_t i = 0; i < text.size();) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        unsigned code = c;
        std::size_t length = 1;
        if (c >= 0xF0) {
            code = c & 0x07u;
            length = 4;
        } else if (c >= 0xE0) {
            code = c & 0x0Fu;
            length = 3;
        } else if (c >= 0xC0) {
            code = c & 0x1Fu;
            length = 2;
        } else if (c >= 0x80) {
            code = '?';
        }
        if (i + length > text.size()) length = text.size() - i;
        for (std::size_t k = 1; k < length; ++k) code = (code << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3Fu);
        i += length;

        if (code < 0x80 || (code >= 0xA0 && code <= 0xFF)) {
            out += static_cast<char>(code);
        } else if (code == 0x2018) {
            out += '\x91';
        } else if (code == 0x2019) {
            out += '\x92';
        } else if (code == 0x201C) {
            out += '\x93';
        } else if (code == 0x201D) {
            out += '\x94';
        } else if (code == 0x2013) {
            out += '\x96';
        } else if (code == 0x2014) {
            out += '\x97';
        } else {
            out += '?';
        }
    }
    return out;
}

double ansi_width(Font font, double size, const std::string& bytes) {
    const short* widths = font == Font::Bold ? helvetica_bold : helvetica;
    double total = 0;
    for (char ch : bytes) {
        unsigned char c = static_cast<unsigned char>(ch);
        total += c >= 32 && c <= 126 ? widths[c - 32] : 556;
    }
    return total * size / 1000.0;
}

std::string number(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.2f", value);
    std::string text = buffer;
    text.erase(text.find_last_not_of('0') + 1);
    if (text.back() == '.') text.pop_back();
    if (text == "-0") text = "0";
    return text;
}

std::string string_literal(const std::string& bytes) {
    std::string out = "(";
    for (char c : bytes) {
        if (c == '(' || c == ')' || c == '\\') out += '\\';
        out += c;
    }
    return out + ")";
}

std::string content_of(const Page& page, double height) {
    std::string out;
    for (const Rect& r : page.rects) {
        out += number(r.gray) + " g " + number(r.x) + " " + number(height - r.y - r.height) + " " +
               number(r.width) + " " + number(r.height) + " re f\n";
    }
    for (const Line& l : page.lines) {
        out += number(l.gray) + " G " + number(l.width) + " w " + number(l.x1) + " " + number(height - l.y1) +
               " m " + number(l.x2) + " " + number(height - l.y2) + " l S\n";
    }
    out += "0 g\n";
    for (const Text& t : page.texts) {
        out += std::string("BT /") + (t.font == Font::Bold ? "F2 " : "F1 ") + number(t.size) + " Tf " +
               number(t.x) + " " + number(height - t.y) + " Td " + string_literal(to_win_ansi(t.text)) + " Tj ET\n";
    }
    return out;
}

}  // namespace

double text_width(Font font, double size, const std::string& text) {
    return ansi_width(font, size, to_win_ansi(text));
}

std::string write(const Document& doc) {
    // Objects 1 to 5 are fixed; each page then has a page object and a content stream.
    std::vector<std::string> objects;
    objects.push_back("<< /Type /Catalog /Pages 2 0 R >>");
    std::string kids;
    for (std::size_t p = 0; p < doc.pages.size(); ++p) {
        if (p > 0) kids += ' ';
        kids += std::to_string(6 + 2 * p) + " 0 R";
    }
    objects.push_back("<< /Type /Pages /Kids [" + kids + "] /Count " + std::to_string(doc.pages.size()) + " >>");
    objects.push_back("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>");
    objects.push_back("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>");
    objects.push_back("<< /Title " + string_literal(to_win_ansi(doc.title)) + " /Creator (headway) >>");
    for (std::size_t p = 0; p < doc.pages.size(); ++p) {
        objects.push_back("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + number(doc.width) + " " +
                          number(doc.height) +
                          "] /Resources << /Font << /F1 3 0 R /F2 4 0 R >> >> /Contents " +
                          std::to_string(7 + 2 * p) + " 0 R >>");
        const std::string content = content_of(doc.pages[p], doc.height);
        objects.push_back("<< /Length " + std::to_string(content.size()) + " >>\nstream\n" + content +
                          "\nendstream");
    }

    std::string out = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
    std::vector<std::size_t> offsets;
    for (std::size_t i = 0; i < objects.size(); ++i) {
        offsets.push_back(out.size());
        out += std::to_string(i + 1) + " 0 obj\n" + objects[i] + "\nendobj\n";
    }
    const std::size_t xref = out.size();
    out += "xref\n0 " + std::to_string(objects.size() + 1) + "\n0000000000 65535 f \n";
    for (std::size_t offset : offsets) {
        char entry[24];
        std::snprintf(entry, sizeof entry, "%010zu 00000 n \n", offset);
        out += entry;
    }
    out += "trailer\n<< /Size " + std::to_string(objects.size() + 1) + " /Root 1 0 R /Info 5 0 R >>\nstartxref\n" +
           std::to_string(xref) + "\n%%EOF\n";
    return out;
}

}  // namespace headway::pdf
