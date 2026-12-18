// gui_charts.cpp
// See GuiCharts.h. Chart widgets drawn with ImDrawList: each widget reserves
// its area with an InvisibleButton (so it can be hovered and clicked), then
// draws into that rectangle.

#include "GuiCharts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gui {

namespace {

// Rounds up to 1, 2 or 5 times a power of ten, for a y axis maximum.
double niceMax(double v) {
    if (v <= 1.0) return 1.0;
    const double p = std::pow(10.0, std::floor(std::log10(v)));
    for (double m : {1.0, 2.0, 5.0, 10.0})
        if (m * p >= v) return m * p;
    return 10.0 * p;
}

bool fileExists(const char *path) {
    std::FILE *f = std::fopen(path, "rb");
    if (!f) return false;
    std::fclose(f);
    return true;
}

ImFont *tryFont(const std::vector<const char *> &paths, float size) {
    for (const char *p : paths)
        if (fileExists(p)) return ImGui::GetIO().Fonts->AddFontFromFileTTF(p, size);
    return nullptr;
}

void dashedVLine(ImDrawList *dl, float x, float y0, float y1, ImU32 c) {
    for (float y = y0; y < y1; y += 7.0f) dl->AddLine(ImVec2(x, y), ImVec2(x, std::min(y + 4.0f, y1)), c, 1.5f);
}

void textRight(ImDrawList *dl, float xRight, float y, ImU32 c, const char *text) {
    dl->AddText(ImVec2(xRight - ImGui::CalcTextSize(text).x, y), c, text);
}

void textCentered(ImDrawList *dl, float xMid, float y, ImU32 c, const char *text) {
    dl->AddText(ImVec2(xMid - ImGui::CalcTextSize(text).x * 0.5f, y), c, text);
}

// Background, horizontal grid lines and y labels shared by the vertical charts.
// Returns the plot rectangle.
void drawFrameAndYAxis(ImDrawList *dl, ImVec2 p0, ImVec2 p1, double yMax, ImVec2 &plot0, ImVec2 &plot1) {
    dl->AddRectFilled(p0, p1, col::kSurface, 8.0f);
    const float lineH = ImGui::GetTextLineHeight();
    plot0 = ImVec2(p0.x + 44.0f, p0.y + lineH * 0.6f + 6.0f);
    plot1 = ImVec2(p1.x - 14.0f, p1.y - lineH * 2.0f - 12.0f);
    for (int i = 0; i <= 2; ++i) {
        const double v = yMax * i / 2.0;
        const float y = plot1.y - (plot1.y - plot0.y) * static_cast<float>(i) / 2.0f;
        dl->AddLine(ImVec2(plot0.x, y), ImVec2(plot1.x, y), i == 0 ? col::kAxis : col::kGrid, 1.0f);
        char buf[32];
        std::snprintf(buf, sizeof buf, "%g", v);
        textRight(dl, plot0.x - 8.0f, y - lineH * 0.5f, col::kTextMuted, buf);
    }
}

}  // namespace

ImVec4 toVec4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

Fonts loadFonts(float scale) {
    Fonts f;
    const std::vector<const char *> regular = {"C:/Windows/Fonts/segoeui.ttf",
                                               "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"};
    const std::vector<const char *> bold = {"C:/Windows/Fonts/segoeuib.ttf",
                                            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"};
    f.body = tryFont(regular, 16.0f * scale);
    if (!f.body) {  // no system font: keep Dear ImGui's built-in font for everything
        f.body = f.bold = f.title = ImGui::GetIO().Fonts->AddFontDefault();
        return f;
    }
    f.bold = tryFont(bold, 16.0f * scale);
    f.title = tryFont(bold, 26.0f * scale);
    if (!f.bold) f.bold = f.body;
    if (!f.title) f.title = f.bold;
    return f;
}

void applyTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle &s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(16, 14);
    s.FramePadding = ImVec2(10, 6);
    s.ItemSpacing = ImVec2(10, 8);
    s.ItemInnerSpacing = ImVec2(8, 6);
    s.CellPadding = ImVec2(8, 5);
    s.ScrollbarSize = 12;
    s.GrabMinSize = 12;
    s.WindowRounding = 0;
    s.ChildRounding = 10;
    s.FrameRounding = 6;
    s.GrabRounding = 6;
    s.PopupRounding = 8;
    s.ScrollbarRounding = 6;
    s.TabRounding = 6;
    s.WindowBorderSize = 0;
    s.ChildBorderSize = 1;
    s.FrameBorderSize = 0;
    s.SeparatorTextBorderSize = 1;

    ImVec4 *c = s.Colors;
    c[ImGuiCol_Text] = toVec4(col::kText);
    c[ImGuiCol_TextDisabled] = toVec4(col::kTextMuted);
    c[ImGuiCol_WindowBg] = toVec4(col::kBackground);
    c[ImGuiCol_ChildBg] = toVec4(col::kSurface);
    c[ImGuiCol_PopupBg] = toVec4(col::rgb(0xEFE6D9));
    c[ImGuiCol_Border] = toVec4(col::kBorder);
    c[ImGuiCol_FrameBg] = toVec4(col::rgb(0xEFE6D9));
    c[ImGuiCol_FrameBgHovered] = toVec4(col::rgb(0xE7D8C3));
    c[ImGuiCol_FrameBgActive] = toVec4(col::rgb(0xC6B7A2));
    c[ImGuiCol_Button] = toVec4(col::rgb(0xE7D8C3));
    c[ImGuiCol_ButtonHovered] = toVec4(col::rgb(0xC6B7A2));
    c[ImGuiCol_ButtonActive] = toVec4(col::rgb(0xA8957C));
    c[ImGuiCol_SliderGrab] = toVec4(col::kAccent);
    c[ImGuiCol_SliderGrabActive] = toVec4(col::rgb(0x8E3B46));
    c[ImGuiCol_CheckMark] = toVec4(col::kAccent);
    c[ImGuiCol_Header] = toVec4(col::rgb(0x6A2931, 80));
    c[ImGuiCol_HeaderHovered] = toVec4(col::rgb(0x6A2931, 45));
    c[ImGuiCol_HeaderActive] = toVec4(col::rgb(0x6A2931, 110));
    c[ImGuiCol_Separator] = toVec4(col::kBorder);
    c[ImGuiCol_Tab] = toVec4(col::rgb(0xEFE6D9));
    c[ImGuiCol_TabHovered] = toVec4(col::rgb(0xC6B7A2));
    c[ImGuiCol_TabActive] = toVec4(col::rgb(0xC6B7A2));
    c[ImGuiCol_TabUnfocused] = toVec4(col::rgb(0xEFE6D9));
    c[ImGuiCol_TabUnfocusedActive] = toVec4(col::rgb(0xC6B7A2));
    c[ImGuiCol_TableHeaderBg] = toVec4(col::rgb(0xEFE6D9));
    c[ImGuiCol_TableBorderStrong] = toVec4(col::kBorder);
    c[ImGuiCol_TableBorderLight] = toVec4(col::kGrid);
    c[ImGuiCol_TableRowBg] = toVec4(col::rgb(0x000000, 0));
    c[ImGuiCol_TableRowBgAlt] = toVec4(col::rgb(0x531B24, 10));
    c[ImGuiCol_ScrollbarBg] = toVec4(col::rgb(0x000000, 0));
    c[ImGuiCol_ScrollbarGrab] = toVec4(col::rgb(0xC6B7A2));
    c[ImGuiCol_ScrollbarGrabHovered] = toVec4(col::rgb(0xA8957C));
    c[ImGuiCol_ScrollbarGrabActive] = toVec4(col::rgb(0xA8957C));
}

std::string withCommas(long long n) {
    std::string digits = std::to_string(n < 0 ? -n : n), out;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return n < 0 ? "-" + out : out;
}

std::string formatDate(int64_t t) {
    // Days since 1970-01-01 -> year, month, day (H. Hinnant's civil_from_days).
    int64_t z = (t >= 0 ? t : t - 86399) / 86400 + 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const int64_t doe = z - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    const int64_t d = doy - (153 * mp + 2) / 5 + 1;
    const int64_t m = mp < 10 ? mp + 3 : mp - 9;
    const int64_t y = yoe + era * 400 + (m <= 2 ? 1 : 0);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d", static_cast<int>(y), static_cast<int>(m), static_cast<int>(d));
    return buf;
}

std::string formatSpan(int64_t seconds) {
    char buf[48];
    const double h = static_cast<double>(seconds) / 3600.0;
    if (h < 1.0) std::snprintf(buf, sizeof buf, "%.0f min", h * 60.0);
    else if (h < 48.0) std::snprintf(buf, sizeof buf, "%.1f h", h);
    else if (h < 24.0 * 730.0) std::snprintf(buf, sizeof buf, "%.0f days", h / 24.0);
    else std::snprintf(buf, sizeof buf, "%.1f years", h / (24.0 * 365.25));
    return buf;
}

void badge(const char *text, ImU32 color, ImU32 textColor) {
    const ImVec2 ts = ImGui::CalcTextSize(text);
    const ImVec2 pad(10, 4);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const ImVec2 size(ts.x + pad.x * 2 + 14, ts.y + pad.y * 2);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), (color & 0x00FFFFFF) | (40u << 24), size.y * 0.5f);
    dl->AddRect(p, ImVec2(p.x + size.x, p.y + size.y), (color & 0x00FFFFFF) | (150u << 24), size.y * 0.5f);
    dl->AddCircleFilled(ImVec2(p.x + pad.x + 4, p.y + size.y * 0.5f), 4.0f, color);
    dl->AddText(ImVec2(p.x + pad.x + 14, p.y + pad.y), textColor, text);
    ImGui::Dummy(size);
}

void statTile(const Fonts &f, const char *label, const std::string &value, const std::string &note, float width) {
    const float lineH = ImGui::GetTextLineHeight();
    const float height = lineH * 2.0f + f.title->FontSize + ImGui::GetStyle().ItemSpacing.y * 2.0f + 2.0f * 9.0f + 4.0f;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 9));
    ImGui::BeginChild(label, ImVec2(width, height), ImGuiChildFlags_Border, ImGuiWindowFlags_NoScrollbar);
    ImGui::TextDisabled("%s", label);
    ImGui::PushFont(f.title);
    ImGui::TextUnformatted(value.c_str());
    ImGui::PopFont();
    ImGui::TextDisabled("%s", note.c_str());
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

void meter(float fraction, ImU32 color, ImVec2 size) {
    fraction = std::max(0.0f, std::min(1.0f, fraction));
    ImVec2 p = ImGui::GetCursorScreenPos();
    const float lineH = ImGui::GetTextLineHeight();
    p.y += (lineH - size.y) * 0.5f;  // centre on the text line
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), col::rgb(0xE7D8C3), size.y * 0.5f);
    if (fraction > 0.0f)
        dl->AddRectFilled(p, ImVec2(p.x + std::max(size.y, size.x * fraction), p.y + size.y), color, size.y * 0.5f);
    ImGui::Dummy(ImVec2(size.x, std::max(size.y, lineH)));
}

void legend(const std::vector<const char *> &names, const std::vector<ImU32> &colors) {
    for (size_t i = 0; i < names.size(); ++i) {
        if (i > 0) ImGui::SameLine(0, 18);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float lineH = ImGui::GetTextLineHeight();
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + lineH * 0.5f - 5),
                                                  ImVec2(p.x + 10, p.y + lineH * 0.5f + 5), colors[i], 2.0f);
        ImGui::Dummy(ImVec2(14, lineH));
        ImGui::SameLine(0, 4);
        ImGui::TextDisabled("%s", names[i]);
    }
}

int donutChart(const char *id, const Fonts &f, const std::vector<double> &values, const std::vector<ImU32> &colors,
               const std::vector<std::string> &names, const char *centerBig, const char *centerSmall, float diameter,
               const char *unit) {
    const float kPi = 3.14159265358979f;
    ImGui::InvisibleButton(id, ImVec2(diameter, diameter));
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 p0 = ImGui::GetItemRectMin();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const ImVec2 c(p0.x + diameter * 0.5f, p0.y + diameter * 0.5f);
    const float outer = diameter * 0.5f - 5.0f, inner = outer * 0.64f;
    const float mid = (outer + inner) * 0.5f, thick = outer - inner;

    double total = 0.0;
    int nonZero = 0;
    for (double v : values)
        if (v > 0.0) {
            total += v;
            ++nonZero;
        }

    // which slice is under the mouse
    int hover = -1;
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const float dx = mouse.x - c.x, dy = mouse.y - c.y, dist = std::sqrt(dx * dx + dy * dy);
    if (hovered && total > 0.0 && dist >= inner - 2.0f && dist <= outer + 4.0f) {
        float ang = std::atan2(dy, dx) + kPi * 0.5f;  // 0 at 12 o'clock, clockwise
        if (ang < 0.0f) ang += 2.0f * kPi;
        double acc = 0.0;
        for (size_t i = 0; i < values.size(); ++i) {
            if (values[i] <= 0.0) continue;
            acc += values[i];
            if (ang <= static_cast<float>(acc / total) * 2.0f * kPi) {
                hover = static_cast<int>(i);
                break;
            }
        }
    }

    dl->AddCircle(c, mid, col::rgb(0xEFE6D9), 96, thick);  // empty ring under the slices
    if (total > 0.0) {
        const float gap = nonZero > 1 ? 0.035f : 0.0f;  // small surface gap between slices
        float a = -kPi * 0.5f;
        for (size_t i = 0; i < values.size(); ++i) {
            if (values[i] <= 0.0) continue;
            const float sweep = static_cast<float>(values[i] / total) * 2.0f * kPi;
            const float a0 = a + gap * 0.5f, a1 = a + sweep - gap * 0.5f;
            if (a1 > a0) {
                const bool h = static_cast<int>(i) == hover;
                const int segs = std::max(4, static_cast<int>(sweep * 24.0f));
                dl->PathArcTo(c, h ? mid + 2.0f : mid, a0, a1, segs);
                dl->PathStroke(colors[i], 0, h ? thick + 6.0f : thick);
            }
            a += sweep;
        }
    }

    // centre text
    ImGui::PushFont(f.title);
    const ImVec2 bs = ImGui::CalcTextSize(centerBig);
    const float bigH = ImGui::GetTextLineHeight();
    ImGui::PopFont();
    const float smallH = centerSmall && *centerSmall ? ImGui::GetTextLineHeight() : 0.0f;
    const float top = c.y - (bigH + smallH) * 0.5f;
    dl->AddText(f.title, f.title->FontSize, ImVec2(c.x - bs.x * 0.5f, top), col::kText, centerBig);
    if (smallH > 0.0f) textCentered(dl, c.x, top + bigH, col::kTextMuted, centerSmall);

    if (hover >= 0) {
        const double v = values[static_cast<size_t>(hover)];
        ImGui::SetTooltip("%s: %.4g %s (%.0f%%)", names[static_cast<size_t>(hover)].c_str(), v, unit,
                          100.0 * v / total);
    }
    return hover;
}

void legendList(const std::vector<std::string> &names, const std::vector<ImU32> &colors,
                const std::vector<double> &values, const char *valueFormat, int highlight) {
    double total = 0.0;
    for (double v : values) total += std::max(0.0, v);
    float nameW = 0.0f;
    for (const std::string &n : names) nameW = std::max(nameW, ImGui::CalcTextSize(n.c_str()).x);
    const float lineH = ImGui::GetTextLineHeight(), rowH = lineH + 8.0f;
    const float valueX = 22.0f + nameW + 16.0f, pctX = valueX + 64.0f, width = pctX + 44.0f;
    ImDrawList *dl = ImGui::GetWindowDrawList();
    for (size_t i = 0; i < names.size(); ++i) {
        ImGui::Dummy(ImVec2(width, rowH));
        const ImVec2 p = ImGui::GetItemRectMin();
        const float ty = p.y + (rowH - lineH) * 0.5f;
        if (static_cast<int>(i) == highlight)
            dl->AddRectFilled(ImVec2(p.x - 4, p.y), ImVec2(p.x + width, p.y + rowH), col::kGrid, 4.0f);
        dl->AddRectFilled(ImVec2(p.x, p.y + rowH * 0.5f - 6), ImVec2(p.x + 12, p.y + rowH * 0.5f + 6), colors[i], 3.0f);
        dl->AddText(ImVec2(p.x + 22, ty), col::kText, names[i].c_str());
        char buf[48];
        std::snprintf(buf, sizeof buf, valueFormat, values[i]);
        textRight(dl, p.x + pctX - 10, ty, col::kText, buf);
        if (total > 0.0) std::snprintf(buf, sizeof buf, "%.0f%%", 100.0 * std::max(0.0, values[i]) / total);
        else std::snprintf(buf, sizeof buf, "-");
        textRight(dl, p.x + width, ty, col::kTextMuted, buf);
    }
}

void histogramChart(const char *id, const std::vector<int> &counts, double lo, double hi, double markerValue,
                    const char *markerLabel, const char *xLabel, const char *unit, ImVec2 size) {
    ImGui::InvisibleButton(id, size);
    const ImVec2 p0 = ImGui::GetItemRectMin(), p1 = ImGui::GetItemRectMax();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const int maxCount = counts.empty() ? 0 : *std::max_element(counts.begin(), counts.end());
    const double yMax = niceMax(maxCount);
    ImVec2 a, b;
    drawFrameAndYAxis(dl, p0, p1, yMax, a, b);
    const float lineH = ImGui::GetTextLineHeight();
    const int n = static_cast<int>(counts.size());
    if (n == 0) return;
    const float bw = (b.x - a.x) / n;

    // hovered bin
    int hover = -1;
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    if (ImGui::IsItemHovered() && mouse.x >= a.x && mouse.x < b.x && mouse.y >= a.y && mouse.y <= b.y)
        hover = std::min(n - 1, static_cast<int>((mouse.x - a.x) / bw));

    for (int i = 0; i < n; ++i) {
        if (counts[i] == 0) continue;
        const float h = std::max(2.0f, static_cast<float>((b.y - a.y) * counts[i] / yMax));
        const float x0 = a.x + bw * i + 1.0f, x1 = a.x + bw * (i + 1) - 1.0f;  // 2 px gap between bars
        dl->AddRectFilled(ImVec2(x0, b.y - h), ImVec2(x1, b.y), i == hover ? col::rgb(0x8E3B46) : col::kAccent,
                          std::min(3.0f, (x1 - x0) * 0.5f), ImDrawFlags_RoundCornersTop);
    }
    // x ticks: 5 intervals
    for (int i = 0; i <= 5; ++i) {
        const double v = lo + (hi - lo) * i / 5.0;
        const float x = a.x + (b.x - a.x) * static_cast<float>(i) / 5.0f;
        dl->AddLine(ImVec2(x, b.y), ImVec2(x, b.y + 4), col::kAxis);
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.0f", v);
        textCentered(dl, x, b.y + 5, col::kTextMuted, buf);
    }
    textCentered(dl, (a.x + b.x) * 0.5f, b.y + lineH + 8, col::kTextMuted, xLabel);

    if (markerValue >= lo && markerValue <= hi) {
        const float x = a.x + static_cast<float>((markerValue - lo) / (hi - lo)) * (b.x - a.x);
        dashedVLine(dl, x, a.y, b.y, col::kText);
        const float tw = ImGui::CalcTextSize(markerLabel).x;
        const float tx = x + 6 + tw > b.x ? x - 6 - tw : x + 6;  // keep the label inside the plot
        dl->AddText(ImVec2(tx, a.y - lineH * 0.6f), col::kText, markerLabel);
    }

    if (hover >= 0) {
        const double w = (hi - lo) / n;
        ImGui::SetTooltip("%s %.0f to %.0f: %d %s", xLabel, lo + w * hover, lo + w * (hover + 1), counts[hover],
                          unit);
    }
}

void barChart(const char *id, const std::vector<int> &counts, const std::vector<std::string> &labels,
              const char *xLabel, const char *unit, ImVec2 size) {
    ImGui::InvisibleButton(id, size);
    const ImVec2 p0 = ImGui::GetItemRectMin(), p1 = ImGui::GetItemRectMax();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const int maxCount = counts.empty() ? 0 : *std::max_element(counts.begin(), counts.end());
    const double yMax = niceMax(maxCount);
    ImVec2 a, b;
    drawFrameAndYAxis(dl, p0, p1, yMax, a, b);
    const float lineH = ImGui::GetTextLineHeight();
    const int n = static_cast<int>(counts.size());
    if (n == 0) return;
    const float slot = (b.x - a.x) / n;
    const float bw = std::min(slot * 0.62f, 46.0f);

    int hover = -1;
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    if (ImGui::IsItemHovered() && mouse.x >= a.x && mouse.x < b.x)
        hover = std::min(n - 1, static_cast<int>((mouse.x - a.x) / slot));

    for (int i = 0; i < n; ++i) {
        const float mid = a.x + slot * (i + 0.5f);
        if (i == hover) dl->AddRectFilled(ImVec2(a.x + slot * i, a.y), ImVec2(a.x + slot * (i + 1), b.y), col::kGrid);
        if (counts[i] > 0) {
            const float h = std::max(2.0f, static_cast<float>((b.y - a.y) * counts[i] / yMax));
            dl->AddRectFilled(ImVec2(mid - bw * 0.5f, b.y - h), ImVec2(mid + bw * 0.5f, b.y),
                              i == hover ? col::rgb(0x8E3B46) : col::kAccent, 3.0f, ImDrawFlags_RoundCornersTop);
        }
        textCentered(dl, mid, b.y + 5, col::kTextMuted, labels[i].c_str());
    }
    textCentered(dl, (a.x + b.x) * 0.5f, b.y + lineH + 8, col::kTextMuted, xLabel);
    if (hover >= 0) ImGui::SetTooltip("%s %s: %d %s", xLabel, labels[hover].c_str(), counts[hover], unit);
}

int stackedBars(const char *id, const std::vector<StackedRow> &rows, const std::vector<const char *> &partNames,
                const std::vector<ImU32> &colors, double maxTotal, int selectedRow, float rowHeight, float width) {
    const float lineH = ImGui::GetTextLineHeight();
    const float labelW = 92.0f, valueW = 48.0f, axisH = lineH + 8.0f;
    const ImVec2 size(width, rowHeight * rows.size() + axisH);
    ImGui::InvisibleButton(id, size);
    const bool clicked = ImGui::IsItemClicked();
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 p0 = ImGui::GetItemRectMin();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const float x0 = p0.x + labelW, x1 = p0.x + width - valueW;
    const float yEnd = p0.y + rowHeight * rows.size();

    // vertical grid at 0, 25, 50, 75, 100 % of the scale
    for (int i = 0; i <= 4; ++i) {
        const float x = x0 + (x1 - x0) * i / 4.0f;
        dl->AddLine(ImVec2(x, p0.y), ImVec2(x, yEnd), i == 0 ? col::kAxis : col::kGrid);
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.0f", maxTotal * i / 4.0);
        textCentered(dl, x, yEnd + 4, col::kTextMuted, buf);
    }

    int hover = -1;
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    if (hovered && mouse.y >= p0.y && mouse.y < yEnd)
        hover = std::min(static_cast<int>(rows.size()) - 1, static_cast<int>((mouse.y - p0.y) / rowHeight));

    for (size_t r = 0; r < rows.size(); ++r) {
        const float y0 = p0.y + rowHeight * r, y1 = y0 + rowHeight;
        if (static_cast<int>(r) == selectedRow)
            dl->AddRectFilled(ImVec2(p0.x, y0), ImVec2(p0.x + width, y1), col::kAccentSoft, 4.0f);
        else if (static_cast<int>(r) == hover)
            dl->AddRectFilled(ImVec2(p0.x, y0), ImVec2(p0.x + width, y1), col::kGrid, 4.0f);
        dl->AddText(ImVec2(p0.x + 6, y0 + (rowHeight - lineH) * 0.5f), col::kText, rows[r].label.c_str());

        const float barTop = y0 + rowHeight * 0.2f, barBottom = y1 - rowHeight * 0.2f;
        float x = x0;
        double total = 0.0;
        int last = -1;
        for (size_t k = 0; k < rows[r].parts.size(); ++k)
            if (rows[r].parts[k] > 0.0) last = static_cast<int>(k);
        for (size_t k = 0; k < rows[r].parts.size(); ++k) {
            const double v = rows[r].parts[k];
            total += v;
            if (v <= 0.0) continue;
            const float w = static_cast<float>((x1 - x0) * v / maxTotal);
            const float gap = w > 3.0f ? 2.0f : 0.0f;  // 2 px surface gap between segments
            const bool isLast = static_cast<int>(k) == last;
            dl->AddRectFilled(ImVec2(x, barTop), ImVec2(x + w - (isLast ? 0.0f : gap), barBottom), colors[k],
                              isLast ? 3.0f : 0.0f, ImDrawFlags_RoundCornersRight);
            x += w;
        }
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.1f", total);
        dl->AddText(ImVec2(x + 6, y0 + (rowHeight - lineH) * 0.5f), col::kText, buf);
    }

    if (hover >= 0) {
        const StackedRow &row = rows[static_cast<size_t>(hover)];
        ImGui::BeginTooltip();
        ImGui::TextUnformatted(row.label.c_str());
        double total = 0.0;
        for (size_t k = 0; k < row.parts.size(); ++k) {
            total += row.parts[k];
            legend({partNames[k]}, {colors[k]});
            ImGui::SameLine(170);
            ImGui::Text("%5.1f", row.parts[k]);
        }
        ImGui::Separator();
        ImGui::Text("Total");
        ImGui::SameLine(170);
        ImGui::Text("%5.1f", total);
        ImGui::EndTooltip();
        if (clicked) return hover;
    }
    return -1;
}

void timelineRow(const char *id, const std::string &label, const std::vector<TimelineDot> &dots, int64_t axisStart,
                 int64_t axisEnd, bool hasWindow, int64_t windowStart, int64_t windowEnd, float labelWidth,
                 float width) {
    const float rowH = 40.0f, pad = 10.0f, radius = 5.0f;
    ImGui::InvisibleButton(id, ImVec2(width, rowH));
    const ImVec2 p0 = ImGui::GetItemRectMin();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const float lineH = ImGui::GetTextLineHeight();
    const float t0 = p0.x + labelWidth + pad, t1 = p0.x + width - pad, midY = p0.y + rowH * 0.5f;

    // label, clipped to its column
    dl->PushClipRect(p0, ImVec2(p0.x + labelWidth - 6, p0.y + rowH), true);
    dl->AddText(ImVec2(p0.x, midY - lineH * 0.5f), col::kText, label.c_str());
    dl->PopClipRect();

    auto xOf = [&](int64_t t) {
        if (axisEnd <= axisStart) return (t0 + t1) * 0.5f;
        return t0 + static_cast<float>(static_cast<double>(t - axisStart) / static_cast<double>(axisEnd - axisStart)) *
                        (t1 - t0);
    };

    dl->AddRectFilled(ImVec2(t0 - pad, p0.y + 3), ImVec2(t1 + pad, p0.y + rowH - 3), col::rgb(0xEFE6D9), 6.0f);
    dl->AddLine(ImVec2(t0, midY), ImVec2(t1, midY), col::kAxis, 1.0f);
    if (hasWindow) {  // densest window, at least 8 px wide so a 24 h window stays visible on a long axis
        float wx0 = xOf(windowStart), wx1 = xOf(windowEnd);
        if (wx1 - wx0 < 8.0f) {
            const float m = (wx0 + wx1) * 0.5f;
            wx0 = m - 4.0f;
            wx1 = m + 4.0f;
        }
        dl->AddRectFilled(ImVec2(wx0 - radius, p0.y + 5), ImVec2(wx1 + radius, p0.y + rowH - 5),
                          col::rgb(0xC97B84, 55), 4.0f);
    }

    // Dots, oldest first. Dots that would overlap move to a second or third lane.
    std::vector<size_t> order(dots.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return dots[a].time < dots[b].time; });
    const float laneY[3] = {midY, midY - 9.0f, midY + 9.0f};
    float laneLastX[3] = {-1e9f, -1e9f, -1e9f};
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    int hover = -1;
    float hoverDist = 9.0f;
    // a cluster = dots closer than one dot width to the cluster's first dot
    float clusterX = -1e9f;
    int clusterSize = 0;
    auto labelCluster = [&]() {  // more dots than lanes: write how many
        if (clusterSize <= 3) return;
        char buf[16];
        std::snprintf(buf, sizeof buf, "%d", clusterSize);
        const float tx = clusterX + radius + 6.0f + ImGui::CalcTextSize(buf).x > t1 + pad
                             ? clusterX - radius - 6.0f - ImGui::CalcTextSize(buf).x
                             : clusterX + radius + 6.0f;
        dl->AddText(ImVec2(tx, midY - lineH * 0.5f), col::kText, buf);
    };
    for (size_t i : order) {
        const float x = xOf(dots[i].time);
        if (x - clusterX >= radius * 2.0f) {
            labelCluster();
            clusterX = x;
            clusterSize = 0;
        }
        ++clusterSize;
        int lane = 0;
        while (lane < 2 && x - laneLastX[lane] < radius * 2.0f) ++lane;
        laneLastX[lane] = x;
        const ImVec2 c(x, laneY[lane]);
        dl->AddCircleFilled(c, radius + 2.0f, col::kSurface);  // 2 px ring separates overlapping dots
        dl->AddCircleFilled(c, radius, dots[i].inWindow ? col::kAccent : col::rgb(0xA8957C));
        const float d = std::hypot(mouse.x - c.x, mouse.y - c.y);
        if (ImGui::IsItemHovered() && d < hoverDist) {
            hoverDist = d;
            hover = static_cast<int>(i);
        }
    }
    labelCluster();
    if (hover >= 0) ImGui::SetTooltip("%s", dots[static_cast<size_t>(hover)].tooltip.c_str());
}

int networkGraph(const char *id, const std::vector<NetNode> &nodes, const std::vector<NetEdge> &edges, ImVec2 size) {
    ImGui::InvisibleButton(id, size);
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 p0 = ImGui::GetItemRectMin();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, ImVec2(p0.x + size.x, p0.y + size.y), col::kSurface, 8.0f);
    const float lineH = ImGui::GetTextLineHeight();
    // keep room for labels around the nodes
    const float mx = 130.0f, myTop = 30.0f + lineH, myBottom = 26.0f + lineH;
    auto pos = [&](const NetNode &n) {
        return ImVec2(p0.x + mx + n.x * (size.x - 2 * mx), p0.y + myTop + n.y * (size.y - myTop - myBottom));
    };
    const ImVec2 mouse = ImGui::GetIO().MousePos;

    int hoverNode = -1;
    for (size_t i = 0; i < nodes.size(); ++i) {
        const ImVec2 c = pos(nodes[i]);
        if (hovered && std::hypot(mouse.x - c.x, mouse.y - c.y) <= nodes[i].radius + 3.0f) hoverNode = static_cast<int>(i);
    }
    int hoverEdge = -1;
    if (hovered && hoverNode < 0) {
        float best = 5.0f;
        for (size_t k = 0; k < edges.size(); ++k) {
            const ImVec2 a = pos(nodes[static_cast<size_t>(edges[k].a)]), b = pos(nodes[static_cast<size_t>(edges[k].b)]);
            const float dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy;
            float t = len2 > 0 ? ((mouse.x - a.x) * dx + (mouse.y - a.y) * dy) / len2 : 0.0f;
            t = std::max(0.0f, std::min(1.0f, t));
            const float d = std::hypot(mouse.x - (a.x + t * dx), mouse.y - (a.y + t * dy));
            if (d < best) {
                best = d;
                hoverEdge = static_cast<int>(k);
            }
        }
    }

    // edges: when a node is hovered, the others fade
    for (size_t k = 0; k < edges.size(); ++k) {
        const NetEdge &e = edges[k];
        const ImVec2 a = pos(nodes[static_cast<size_t>(e.a)]), b = pos(nodes[static_cast<size_t>(e.b)]);
        const bool touches = hoverNode >= 0 && (e.a == hoverNode || e.b == hoverNode);
        ImU32 c = e.color;
        if (hoverNode >= 0 && !touches) c = (c & 0x00FFFFFF) | (50u << 24);
        const float th = e.thickness + ((touches || static_cast<int>(k) == hoverEdge) ? 2.0f : 0.0f);
        if (e.dashed) {
            const float len = std::hypot(b.x - a.x, b.y - a.y);
            const int dashes = std::max(1, static_cast<int>(len / 9.0f));
            for (int i = 0; i < dashes; i += 2) {
                const float t0 = static_cast<float>(i) / dashes, t1 = static_cast<float>(i + 1) / dashes;
                dl->AddLine(ImVec2(a.x + (b.x - a.x) * t0, a.y + (b.y - a.y) * t0),
                            ImVec2(a.x + (b.x - a.x) * t1, a.y + (b.y - a.y) * t1), c, th);
            }
        } else {
            dl->AddLine(a, b, c, th);
        }
    }
    // nodes
    for (size_t i = 0; i < nodes.size(); ++i) {
        const NetNode &n = nodes[i];
        const ImVec2 c = pos(n);
        const bool h = static_cast<int>(i) == hoverNode;
        dl->AddCircleFilled(c, n.radius + 3.0f, col::kSurface);
        dl->AddCircleFilled(c, n.radius + (h ? 2.0f : 0.0f), n.color);
        if (!n.text.empty()) textCentered(dl, c.x, c.y - lineH * 0.5f, col::kHeaderText, n.text.c_str());
        if (!n.label.empty()) {
            const float tw = ImGui::CalcTextSize(n.label.c_str()).x;
            ImVec2 tp;
            if (n.side == LabelSide::Below) tp = ImVec2(c.x - tw * 0.5f, c.y + n.radius + 4.0f);
            else if (n.side == LabelSide::Above) tp = ImVec2(c.x - tw * 0.5f, c.y - n.radius - 4.0f - lineH);
            else if (n.side == LabelSide::Left) tp = ImVec2(c.x - n.radius - 8.0f - tw, c.y - lineH * 0.5f);
            else tp = ImVec2(c.x + n.radius + 8.0f, c.y - lineH * 0.5f);
            dl->AddText(tp, h ? col::kText : col::kTextMuted, n.label.c_str());
        }
    }
    if (hoverNode >= 0 && !nodes[static_cast<size_t>(hoverNode)].tooltip.empty())
        ImGui::SetTooltip("%s", nodes[static_cast<size_t>(hoverNode)].tooltip.c_str());
    else if (hoverEdge >= 0 && !edges[static_cast<size_t>(hoverEdge)].tooltip.empty())
        ImGui::SetTooltip("%s", edges[static_cast<size_t>(hoverEdge)].tooltip.c_str());
    return hoverNode;
}

void timelineAxis(int64_t axisStart, int64_t axisEnd, float labelWidth, float width) {
    const float pad = 10.0f, lineH = ImGui::GetTextLineHeight();
    ImGui::Dummy(ImVec2(width, lineH + 4));
    const ImVec2 p0 = ImGui::GetItemRectMin();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const float t0 = p0.x + labelWidth + pad, t1 = p0.x + width - pad;
    if (axisEnd <= axisStart) {
        textCentered(dl, (t0 + t1) * 0.5f, p0.y, col::kTextMuted, formatDate(axisStart).c_str());
        return;
    }
    const int ticks = (t1 - t0) > 520.0f ? 4 : 2;
    for (int i = 0; i <= ticks; ++i) {
        const float x = t0 + (t1 - t0) * i / ticks;
        const int64_t t = axisStart + static_cast<int64_t>((axisEnd - axisStart) * (static_cast<double>(i) / ticks));
        std::string s = formatDate(t);
        if (axisEnd - axisStart < 3 * 86400) {  // short span: add the time of day
            const int64_t sec = ((t % 86400) + 86400) % 86400;
            char hm[16];
            std::snprintf(hm, sizeof hm, " %02d:%02d", static_cast<int>(sec / 3600), static_cast<int>(sec % 3600 / 60));
            s += hm;
        }
        if (i == 0) dl->AddText(ImVec2(x - pad, p0.y), col::kTextMuted, s.c_str());
        else if (i == ticks) textRight(dl, x + pad, p0.y, col::kTextMuted, s.c_str());
        else textCentered(dl, x, p0.y, col::kTextMuted, s.c_str());
    }
}

}  // namespace gui
