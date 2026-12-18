// GuiCharts.h
// Small chart widgets for the ReviewShield GUI, drawn with Dear ImGui's draw
// list (no extra library): theme and fonts, stat tiles, a meter, a histogram,
// a vertical bar chart, a donut (pie) chart, stacked horizontal bars and a
// review timeline.
// The numbers they draw come from AnalysisModel and ChartData, which are tested
// without a window. Every chart has a hover tooltip with the exact values.
// A ranked group is a suspicious pattern, NOT proof of fraud.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "imgui.h"

namespace gui {

// Colours: wine and cream theme (#531B24, #6A2931, #C6B7A2, #E7D8C3,
// #F3ECE2), with a few muted extra hues so that the five score components and
// the risk bands stay distinguishable. Series always use the same order.
namespace col {
constexpr ImU32 rgb(unsigned hex, unsigned alpha = 255) {
    return IM_COL32((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, alpha);
}
const ImU32 kBackground = rgb(0xF3ECE2);
const ImU32 kSurface = rgb(0xFBF7F1);     // panels and chart background
const ImU32 kSurfaceRaised = rgb(0xF7F1E8);
const ImU32 kBorder = rgb(0xC6B7A2);
const ImU32 kGrid = rgb(0xE7D8C3);
const ImU32 kAxis = rgb(0xA8957C);
const ImU32 kText = rgb(0x2E1418);
const ImU32 kTextMuted = rgb(0x75605A);
const ImU32 kAccent = rgb(0x6A2931);      // single-series charts, selection
const ImU32 kAccentSoft = rgb(0x6A2931, 60);
// Score components, in this fixed order everywhere.
const ImU32 kTiming = rgb(0x6A2931);
const ImU32 kRating = rgb(0xC97B84);
const ImU32 kJaccard = rgb(0x3E6B68);
const ImU32 kShared = rgb(0x5B7FA3);
const ImU32 kSize = rgb(0xB08D57);
// Data-kind badges (always shown with their text label).
const ImU32 kReal = rgb(0x9A5B13);
const ImU32 kSynthetic = rgb(0x2F5D8A);
const ImU32 kDisclaimer = rgb(0x6A2931);
const ImU32 kError = rgb(0xB42318);
const ImU32 kHeaderBg = rgb(0x531B24);    // title band
const ImU32 kHeaderText = rgb(0xF3ECE2);
const ImU32 kHeaderMuted = rgb(0xC6B7A2);
}  // namespace col

ImVec4 toVec4(ImU32 c);

// Fonts loaded by loadFonts. Any of them may be the default ImGui font if no
// system font was found.
struct Fonts {
    ImFont *body = nullptr;
    ImFont *bold = nullptr;
    ImFont *title = nullptr;  // large bold: page title, big numbers
};

// Tries Segoe UI (Windows), then DejaVu Sans (Linux); falls back to the
// built-in font. Call once after ImGui::CreateContext.
Fonts loadFonts(float scale = 1.0f);
// Rounded dark theme with the colours above.
void applyTheme();

// "18640" -> "18,640".
std::string withCommas(long long n);
// Timestamp (seconds since 1970-01-01, as CsvLoader stores it) -> "2018-02-04".
std::string formatDate(int64_t t);
// "45 min", "3.5 h", "12 days", "2.3 years".
std::string formatSpan(int64_t seconds);

// A small coloured pill with text, e.g. "REAL DATA".
void badge(const char *text, ImU32 color, ImU32 textColor = col::kText);
// A stat tile: small label, big value, muted note underneath.
void statTile(const Fonts &f, const char *label, const std::string &value, const std::string &note, float width);
// Horizontal meter filled to fraction (0-1).
void meter(float fraction, ImU32 color, ImVec2 size);
// Legend: one coloured square and name per entry, on one line.
void legend(const std::vector<const char *> &names, const std::vector<ImU32> &colors);

// Donut (pie) chart: one slice per value, in `colors` order, starting at 12
// o'clock and going clockwise. Text in the middle: `centerBig` in the title font
// and `centerSmall` under it. Hover a slice for its name, value and share.
// Returns the slice hovered this frame, or -1.
int donutChart(const char *id, const Fonts &f, const std::vector<double> &values, const std::vector<ImU32> &colors,
               const std::vector<std::string> &names, const char *centerBig, const char *centerSmall, float diameter,
               const char *unit);

// Vertical legend for a donut: colour square, name, value and share of the
// total on each line. The `highlight` row (e.g. the hovered slice) is brighter.
void legendList(const std::vector<std::string> &names, const std::vector<ImU32> &colors,
                const std::vector<double> &values, const char *valueFormat, int highlight = -1);

// Histogram of counts over [lo, hi]. A dashed vertical marker is drawn at
// markerValue if it is inside [lo, hi] (pass a negative value for none).
void histogramChart(const char *id, const std::vector<int> &counts, double lo, double hi, double markerValue,
                    const char *markerLabel, const char *xLabel, const char *unit, ImVec2 size);

// Vertical bars, one per label.
void barChart(const char *id, const std::vector<int> &counts, const std::vector<std::string> &labels,
              const char *xLabel, const char *unit, ImVec2 size);

// Horizontal stacked bars, one row per label, segments in `colors` order.
// The scale runs 0..maxTotal. Returns the row clicked this frame, or -1.
struct StackedRow {
    std::string label;
    std::vector<double> parts;
};
int stackedBars(const char *id, const std::vector<StackedRow> &rows, const std::vector<const char *> &partNames,
                const std::vector<ImU32> &colors, double maxTotal, int selectedRow, float rowHeight, float width);

// One row of the review timeline: the member reviews of one business on a
// shared time axis [axisStart, axisEnd], and the densest window shaded.
struct TimelineDot {
    int64_t time = 0;
    bool inWindow = false;
    std::string tooltip;
};
void timelineRow(const char *id, const std::string &label, const std::vector<TimelineDot> &dots, int64_t axisStart,
                 int64_t axisEnd, bool hasWindow, int64_t windowStart, int64_t windowEnd, float labelWidth,
                 float width);
// Node graph. Node positions are given in [0, 1] x [0, 1] and scaled to the
// widget. Hovering a node highlights its edges and shows its tooltip; hovering
// an edge shows the edge's tooltip. Returns the node hovered, or -1.
enum class LabelSide { Below, Above, Left, Right };
struct NetNode {
    float x = 0.5f, y = 0.5f;
    std::string text;     // short text inside the node, e.g. "3"
    std::string label;    // text next to the node
    std::string tooltip;
    ImU32 color = 0;
    float radius = 16.0f;
    LabelSide side = LabelSide::Below;
};
struct NetEdge {
    int a = 0, b = 0;      // node indices
    float thickness = 2.0f;
    ImU32 color = 0;
    bool dashed = false;
    std::string tooltip;
};
int networkGraph(const char *id, const std::vector<NetNode> &nodes, const std::vector<NetEdge> &edges, ImVec2 size);

// Date labels under the timeline rows.
void timelineAxis(int64_t axisStart, int64_t axisEnd, float labelWidth, float width);

}  // namespace gui
