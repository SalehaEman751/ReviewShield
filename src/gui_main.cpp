// gui_main.cpp
// ReviewShield GUI (Dear ImGui + GLFW + OpenGL 3). The results are split into
// tabs, each with its own charts:
//   Overview          summary tiles, pie charts (score bands, group sizes,
//                     timing bursts) and the score distribution
//   Ranked groups     the ranked table; double-click a row to open it
//   Group details     one group: score gauge and pie, timeline, ratings,
//                     node graph (reviewer network / reviewer-business), reviewers
//   Compare groups    the top 15 groups' scores split into their components
//   How scoring works the score weights and what each component means
// Run from the project root so that data/ paths work:
//   reviewshield_gui [review csv]
// With no argument it loads the real data. Real and synthetic data are always
// separate runs and are labelled on screen. Never reads ground_truth.csv.
// A ranked group is a suspicious pattern, NOT proof of fraud.

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include <GLFW/glfw3.h>

#include "AnalysisModel.h"
#include "ChartData.h"
#include "GuiCharts.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include "imgui.h"

namespace {

const char *kRealPath = "data/reviewshield_clean.csv";
const char *kSyntheticPath = "data/synthetic_rings.csv";
const char *kDisclaimer = "A ranked group is a suspicious pattern, not proof of fraud.";

// Score components, in the order and colours used by every chart.
const std::vector<const char *> kPartNames = {"Timing", "Rating", "Jaccard", "Shared", "Size"};
const std::vector<std::string> kPartLabels = {"Timing (sliding window)", "Rating similarity", "Average Jaccard",
                                              "Shared businesses", "Group size"};
const std::vector<ImU32> kPartColors = {gui::col::kTiming, gui::col::kRating, gui::col::kJaccard, gui::col::kShared,
                                        gui::col::kSize};
// Ordered categories (score bands, group sizes) use one hue, darker to lighter.
const std::vector<ImU32> kBandColors = {gui::col::rgb(0x5E7D4F), gui::col::rgb(0xD08C1F), gui::col::rgb(0x9E1B2C)};
const std::vector<ImU32> kSizeColors = {gui::col::rgb(0x531B24), gui::col::rgb(0x8A3A44), gui::col::rgb(0xC2848B), gui::col::rgb(0xECD0D2)};
const ImU32 kNeutral = gui::col::rgb(0xD9CCBA);
const ImU32 kDotGrey = gui::col::rgb(0xA8957C);
const std::vector<double> kBandCuts = {40.0, 60.0};  // 60 = the evaluation's flag threshold
constexpr int kChartTopN = 15;

enum Tab { kOverview, kRanked, kDetails, kCompare, kHowItWorks, kTabCount };

struct UiState {
    AnalysisModel model;
    RunParams params;
    gui::Fonts fonts;
    float windowHours = 24.0f;
    float minJaccard = 0.7f;
    int topK = 50;
    char pathBuf[512] = "";
    int selectedRank = 0;           // row in model.ranked(), -1 if none
    bool scrollToSelected = false;  // scroll the table to the selected row once
    bool zoomTimeline = true;       // each business on its own time axis
    int openTab = -1;               // tab to switch to on the next frame, -1 = none

    // chart data, recomputed after every run
    std::vector<int> scoreHist, sizeCounts, bandCounts;
    int burstGroups = 0;
    double cutoff = -1.0;
};

DataKind kindForPath(const std::string &path) {
    if (path == kRealPath) return DataKind::Real;
    if (path == kSyntheticPath) return DataKind::Synthetic;
    return DataKind::Other;
}

ImU32 kindColor(DataKind k) {
    return k == DataKind::Real ? gui::col::kReal : k == DataKind::Synthetic ? gui::col::kSynthetic : gui::col::kTextMuted;
}

void runModel(UiState &s, const std::string &path, DataKind kind) {
    s.params.windowHours = s.windowHours;
    s.params.minJaccard = s.minJaccard;
    s.params.topK = s.topK;
    s.model.run(path, kind, s.params);
    std::snprintf(s.pathBuf, sizeof s.pathBuf, "%s", path.c_str());
    s.selectedRank = s.model.ranked().empty() ? -1 : 0;
    s.scrollToSelected = true;
    const std::vector<SuspiciousGroup> &g = s.model.groups();
    s.scoreHist = histogram(groupScores(g), 0.0, 100.0, 20);
    s.sizeCounts = groupSizeCounts(g, 5);  // 2, 3, 4, 5+
    s.bandCounts = scoreBandCounts(g, kBandCuts);
    s.burstGroups = burstGroupCount(g);
    s.cutoff = topKCutoff(g, s.model.ranked());
}

void select(UiState &s, int rank) {
    const int n = static_cast<int>(s.model.ranked().size());
    if (n == 0) return;
    s.selectedRank = std::max(0, std::min(n - 1, rank));
    s.scrollToSelected = true;
}

std::vector<double> partsOf(const SuspiciousGroup &g) {
    const ScoreParts p = scoreParts(g);
    return {p.timing, p.rating, p.jaccard, p.shared, p.size};
}

template <typename T>
std::vector<double> toDoubles(const std::vector<T> &v) {
    return std::vector<double>(v.begin(), v.end());
}

// ---------------------------------------------------------------- small layout helpers

void title(const UiState &s, const char *text) {
    ImGui::PushFont(s.fonts.bold);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
}

void caption(const char *fmt, ...) IM_FMTARGS(1);
void caption(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    ImGui::PushStyleColor(ImGuiCol_Text, gui::toVec4(gui::col::kTextMuted));
    ImGui::TextWrappedV(fmt, args);
    ImGui::PopStyleColor();
    va_end(args);
}

// A bordered panel. Width 0 = the rest of the line.
void beginCard(const char *id, float width, float height) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 12));
    // height 0 = as tall as the content
    ImGui::BeginChild(id, ImVec2(width, height),
                      ImGuiChildFlags_Border | (height <= 0.0f ? ImGuiChildFlags_AutoResizeY : 0),
                      ImGuiWindowFlags_NoScrollbar);
}
void endCard() {
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

// Width of each of n cards on one line.
float cardWidth(int n) {
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    return (ImGui::GetContentRegionAvail().x - spacing * (n - 1)) / n;
}

// A card with a title, a caption, and a donut with its legend beside it.
void donutCard(const UiState &s, const char *id, const char *heading, const char *text, float width, float height,
               const std::vector<double> &values, const std::vector<ImU32> &colors,
               const std::vector<std::string> &names, const char *centerBig, const char *centerSmall,
               const char *unit, const char *valueFormat, float diameter = 170.0f) {
    beginCard(id, width, height);
    title(s, heading);
    caption("%s", text);
    ImGui::Spacing();
    // shrink the donut if the card is too narrow for it and its legend
    float nameW = 0.0f;
    for (const std::string &n : names) nameW = std::max(nameW, ImGui::CalcTextSize(n.c_str()).x);
    const float legendW = nameW + 22.0f + 16.0f + 64.0f + 44.0f;
    diameter = std::max(90.0f, std::min(diameter, ImGui::GetContentRegionAvail().x - legendW - 22.0f));
    const int hover = gui::donutChart("donut", s.fonts, values, colors, names, centerBig, centerSmall, diameter, unit);
    ImGui::SameLine(0, 22);
    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(0, std::max(0.0f, diameter * 0.5f - names.size() * (ImGui::GetTextLineHeight() + 8.0f) * 0.5f)));
    gui::legendList(names, colors, values, valueFormat, hover);
    ImGui::EndGroup();
    endCard();
}

// ---------------------------------------------------------------- always visible

// Wine title band across the top of the window.
void drawHeader(UiState &s) {
    const ImVec2 wp = ImGui::GetWindowPos();
    const float bandH = ImGui::GetCursorPosY() + s.fonts.title->FontSize + 12.0f;
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const ImVec2 bandEnd(wp.x + ImGui::GetWindowWidth(), wp.y + bandH);
    dl->PushClipRect(wp, bandEnd, false);  // the window clips its padding; the band goes edge to edge
    dl->AddRectFilled(wp, bandEnd, gui::col::kHeaderBg);
    dl->PopClipRect();
    ImGui::PushStyleColor(ImGuiCol_Text, gui::toVec4(gui::col::kHeaderText));
    ImGui::PushFont(s.fonts.title);
    ImGui::TextUnformatted("ReviewShield");
    ImGui::PopFont();
    ImGui::PopStyleColor();
    ImGui::SameLine(0, 14);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (s.fonts.title->FontSize - ImGui::GetTextLineHeight()) * 0.5f);
    ImGui::PushStyleColor(ImGuiCol_Text, gui::toVec4(gui::col::kHeaderMuted));
    ImGui::TextUnformatted("Coordinated review group detection");
    ImGui::PopStyleColor();

    const char *label = s.model.kind() == DataKind::Real        ? "REAL DATA"
                        : s.model.kind() == DataKind::Synthetic ? "SYNTHETIC DATA"
                                                                : "OTHER FILE";
    const ImU32 dot = s.model.kind() == DataKind::Real        ? gui::col::rgb(0xF2C46D)
                      : s.model.kind() == DataKind::Synthetic ? gui::col::rgb(0x9CC3E8)
                                                              : gui::col::kHeaderMuted;
    const float badgeW = ImGui::CalcTextSize(label).x + 34.0f;
    ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - badgeW);
    gui::badge(label, dot, gui::col::kHeaderText);
    ImGui::SetCursorPosY(bandH + 10.0f);
}

void drawControls(UiState &s) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 10));
    ImGui::BeginChild("controls", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY);
    if (ImGui::Button("Load real data")) runModel(s, kRealPath, DataKind::Real);
    ImGui::SameLine();
    if (ImGui::Button("Load synthetic data")) runModel(s, kSyntheticPath, DataKind::Synthetic);
    ImGui::SameLine(0, 24);
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("CSV file");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(230);
    ImGui::InputText("##path", s.pathBuf, sizeof s.pathBuf);
    ImGui::SameLine();
    if (ImGui::Button("Load file")) runModel(s, s.pathBuf, kindForPath(s.pathBuf));

    // The three sliders share the width left on this line, or go to a second
    // line on a narrow window.
    const ImGuiStyle &st = ImGui::GetStyle();
    const float fixed = ImGui::CalcTextSize("Window (h)minJaccardTop kRe-runDefaults").x + st.FramePadding.x * 4 +
                        st.ItemSpacing.x * 7 + 16;
    const float minSlider = 80.0f;
    ImGui::SameLine(0, 24);
    float room = ImGui::GetContentRegionAvail().x;
    if (room < fixed + 3 * minSlider) {
        ImGui::NewLine();
        room = ImGui::GetContentRegionAvail().x;
    }
    const float sliderW = std::max(minSlider, std::min(160.0f, (room - fixed) / 3.0f));
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("Window (h)");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(sliderW);
    ImGui::SliderFloat("##window", &s.windowHours, 1.0f, 168.0f, "%.0f");
    ImGui::SameLine();
    ImGui::TextDisabled("minJaccard");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(sliderW);
    ImGui::SliderFloat("##jac", &s.minJaccard, 0.0f, 1.0f, "%.2f");
    ImGui::SameLine();
    ImGui::TextDisabled("Top k");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(sliderW);
    ImGui::SliderInt("##topk", &s.topK, 1, 500);
    ImGui::SameLine(0, 16);
    if (ImGui::Button("Re-run")) runModel(s, s.model.path(), s.model.kind());
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Run the analysis again on the same file with these settings");
    ImGui::SameLine();
    if (ImGui::Button("Defaults")) {
        s.windowHours = 24.0f;
        s.minJaccard = 0.7f;
        s.topK = 50;
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

void drawBanner(const UiState &s) {
    const AnalysisModel &m = s.model;
    ImGui::PushStyleColor(ImGuiCol_Text, gui::toVec4(kindColor(m.kind())));
    ImGui::TextUnformatted(dataKindBanner(m.kind()));
    ImGui::PopStyleColor();
    ImGui::SameLine(0, 20);
    ImGui::PushStyleColor(ImGuiCol_Text, gui::toVec4(gui::col::kDisclaimer));
    ImGui::TextUnformatted(kDisclaimer);
    ImGui::PopStyleColor();
    if (!m.loaded()) {
        ImGui::PushStyleColor(ImGuiCol_Text, gui::toVec4(gui::col::kError));
        ImGui::TextWrapped("Not loaded: %s", m.error().c_str());
        ImGui::PopStyleColor();
    }
}

// ---------------------------------------------------------------- Overview tab

void drawOverview(UiState &s) {
    const AnalysisModel &m = s.model;
    // summary tiles
    {
        const float w = cardWidth(6);
        char note[96];
        std::snprintf(note, sizeof note, "%s rows skipped", gui::withCommas(m.rowsSkipped()).c_str());
        gui::statTile(s.fonts, "Reviews", gui::withCommas(m.rowsRead()), note, w);
        ImGui::SameLine();
        gui::statTile(s.fonts, "Reviewers", gui::withCommas(m.reviewerCount()), "unique user IDs", w);
        ImGui::SameLine();
        gui::statTile(s.fonts, "Businesses", gui::withCommas(m.businessCount()), "unique business IDs", w);
        ImGui::SameLine();
        std::snprintf(note, sizeof note, "Jaccard >= %.2f", m.params().minJaccard);
        gui::statTile(s.fonts, "Similarity edges", gui::withCommas(static_cast<long long>(m.edgeCount())), note, w);
        ImGui::SameLine();
        std::snprintf(note, sizeof note, "showing top %zu", m.ranked().size());
        gui::statTile(s.fonts, "Candidate groups", gui::withCommas(static_cast<long long>(m.groups().size())), note,
                      w);
        ImGui::SameLine();
        char value[32] = "-";
        if (!m.ranked().empty()) std::snprintf(value, sizeof value, "%.1f", m.groups()[m.ranked()[0]].totalScore);
        std::snprintf(note, sizeof note, "of 100, window %.0f h", m.params().windowHours);
        gui::statTile(s.fonts, "Highest score", value, note, w);
    }
    ImGui::Spacing();

    // three pie charts
    const float h = 290.0f, w = cardWidth(3);
    char total[32];
    std::snprintf(total, sizeof total, "%zu", m.groups().size());
    donutCard(s, "bands", "Groups by score band", "Score out of 100. 60 is the flag threshold used in the evaluation.",
              w, h, toDoubles(s.bandCounts), kBandColors, {"Low (under 40)", "Medium (40-60)", "High (60+)"}, total,
              "groups", "groups", "%.0f");
    ImGui::SameLine();
    donutCard(s, "sizes", "Groups by size", "Reviewers per candidate group. Pairs are the most common and the weakest.",
              w, h, toDoubles(s.sizeCounts), kSizeColors, {"2 reviewers", "3 reviewers", "4 reviewers", "5 or more"},
              total, "groups", "groups", "%.0f");
    ImGui::SameLine();
    char bursts[32];
    std::snprintf(bursts, sizeof bursts, "%d", s.burstGroups);
    const double without = static_cast<double>(m.groups().size()) - s.burstGroups;
    char burstText[160];
    std::snprintf(burstText, sizeof burstText,
                  "Groups where at least 2 members reviewed one business within %.0f h of each other.",
                  m.params().windowHours);
    donutCard(s, "bursts", "Timing bursts", burstText, w, h, {static_cast<double>(s.burstGroups), without},
              {gui::col::kRating, kNeutral}, {"With a burst", "No burst"}, bursts, "with a burst", "groups", "%.0f");

    ImGui::Spacing();
    beginCard("histcard", 0, std::max(220.0f, ImGui::GetContentRegionAvail().y));
    title(s, "Score distribution");
    caption("Every candidate group in 5-point bins. The dashed line is the score of the last group kept in the top %zu.",
            m.ranked().size());
    char marker[64];
    std::snprintf(marker, sizeof marker, "top %zu cutoff %.1f", m.ranked().size(), s.cutoff);
    gui::histogramChart("hist", s.scoreHist, 0.0, 100.0, s.cutoff, marker, "Score", "groups",
                        ImVec2(ImGui::GetContentRegionAvail().x, std::max(150.0f, ImGui::GetContentRegionAvail().y)));
    endCard();
}

// ---------------------------------------------------------------- Ranked groups tab

void drawRanked(UiState &s) {
    const AnalysisModel &m = s.model;
    caption("Click a row to select a group. Double-click it, press Enter or use the button to open its details. "
            "Up and down arrows move the selection.");
    if (s.selectedRank >= 0 && s.selectedRank < static_cast<int>(m.ranked().size())) {
        const size_t gi = m.ranked()[static_cast<size_t>(s.selectedRank)];
        char label[80];
        std::snprintf(label, sizeof label, "Open group %zu details", gi + 1);
        if (ImGui::Button(label)) s.openTab = kDetails;
    }
    ImGui::Spacing();

    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY |
                                  ImGuiTableFlags_ScrollX | ImGuiTableFlags_SizingFixedFit |
                                  ImGuiTableFlags_PadOuterX | ImGuiTableFlags_Borders;
    if (!ImGui::BeginTable("ranked", 10, flags)) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Rank", ImGuiTableColumnFlags_WidthFixed, 60.0f);
    ImGui::TableSetupColumn("Group", ImGuiTableColumnFlags_WidthFixed, 70.0f);
    ImGui::TableSetupColumn("Score", ImGuiTableColumnFlags_WidthFixed, 230.0f);
    ImGui::TableSetupColumn("Reviewers", ImGuiTableColumnFlags_WidthFixed, 90.0f);
    ImGui::TableSetupColumn("Shared businesses", ImGuiTableColumnFlags_WidthFixed, 140.0f);
    ImGui::TableSetupColumn("Avg Jaccard", ImGuiTableColumnFlags_WidthFixed, 100.0f);
    ImGui::TableSetupColumn("Timing", ImGuiTableColumnFlags_WidthFixed, 140.0f);
    ImGui::TableSetupColumn("Rating", ImGuiTableColumnFlags_WidthFixed, 140.0f);
    ImGui::TableSetupColumn("Bursts", ImGuiTableColumnFlags_WidthFixed, 80.0f);
    ImGui::TableSetupColumn("Band", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableHeadersRow();

    const float lineH = ImGui::GetTextLineHeight();
    for (size_t r = 0; r < m.ranked().size(); ++r) {
        const size_t gi = m.ranked()[r];
        const SuspiciousGroup &g = m.groups()[gi];
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        char label[32];
        std::snprintf(label, sizeof label, "%zu", r + 1);
        const bool selected = s.selectedRank == static_cast<int>(r);
        if (ImGui::Selectable(label, selected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick,
                              ImVec2(0, lineH + 6)))
            s.selectedRank = static_cast<int>(r);
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) s.openTab = kDetails;
        if (selected && s.scrollToSelected) {
            ImGui::SetScrollHereY(0.3f);
            s.scrollToSelected = false;
        }
        ImGui::TableNextColumn();
        ImGui::Text("%zu", gi + 1);
        ImGui::TableNextColumn();
        ImGui::Text("%5.1f", g.totalScore);
        ImGui::SameLine();
        gui::meter(static_cast<float>(g.totalScore / 100.0), gui::col::kAccent, ImVec2(150, 8));
        ImGui::TableNextColumn();
        ImGui::Text("%zu", g.candidate.reviewers.size());
        ImGui::TableNextColumn();
        ImGui::Text("%zu", g.candidate.sharedBusinesses.size());
        ImGui::TableNextColumn();
        ImGui::Text("%.2f", g.candidate.avgJaccard);
        ImGui::TableNextColumn();
        ImGui::Text("%.2f", g.timingScore);
        ImGui::SameLine();
        gui::meter(static_cast<float>(g.timingScore), gui::col::kTiming, ImVec2(70, 6));
        ImGui::TableNextColumn();
        ImGui::Text("%.2f", g.ratingScore);
        ImGui::SameLine();
        gui::meter(static_cast<float>(g.ratingScore), gui::col::kRating, ImVec2(70, 6));
        ImGui::TableNextColumn();
        if (g.burstBusinesses > 0) {
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + 4, p.y + lineH * 0.5f), 4.0f,
                                                        gui::col::kRating);
        }
        ImGui::Dummy(ImVec2(10, 0));
        ImGui::SameLine(0, 4);
        ImGui::Text("%d/%zu", g.burstBusinesses, g.businesses.size());
        ImGui::TableNextColumn();
        const int band = g.totalScore >= kBandCuts[1] ? 2 : g.totalScore >= kBandCuts[0] ? 1 : 0;
        const char *bandName[] = {"Low", "Medium", "High"};
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + lineH * 0.5f - 5),
                                                  ImVec2(p.x + 10, p.y + lineH * 0.5f + 5), kBandColors[band], 2.0f);
        ImGui::Dummy(ImVec2(12, 0));
        ImGui::SameLine(0, 4);
        ImGui::TextUnformatted(bandName[band]);
    }
    ImGui::EndTable();
}

// ---------------------------------------------------------------- Group details tab

void drawTimeline(UiState &s, size_t gi, const SuspiciousGroup &g) {
    const AnalysisModel &m = s.model;
    ImGui::PushStyleColor(ImGuiCol_Text, gui::toVec4(gui::col::kTextMuted));
    ImGui::TextWrapped("Each dot is one member's review of a shared business. Wine-coloured dots are inside the densest %s "
                       "window for that business (shaded), shown when at least 2 members posted inside one window.",
                       gui::formatSpan(g.windowSeconds).c_str());
    ImGui::PopStyleColor();
    gui::legend({"Member review", "Inside densest window"}, {kDotGrey, gui::col::kAccent});
    ImGui::SameLine(0, 24);
    ImGui::Checkbox("Zoom each business to its own dates", &s.zoomTimeline);

    // the member reviews of each shared business, and the time range of all of them
    struct BizRow {
        const BusinessSignal *b;
        std::vector<gui::TimelineDot> dots;
        std::vector<int64_t> times;
    };
    std::vector<BizRow> all;
    std::vector<int64_t> allTimes;
    for (const BusinessSignal &b : g.businesses) {
        BizRow br{&b, {}, {}};
        for (const MemberReview &r : m.memberReviews(gi, b.business)) {
            const bool in = b.maxInWindow >= 2 && r.timestamp >= b.windowStart && r.timestamp <= b.windowEnd;
            char tip[256];
            std::snprintf(tip, sizeof tip, "%s\n%.1f stars\n%s%s", r.reviewer.c_str(), r.stars, r.date.c_str(),
                          in ? "\ninside the densest window" : "");
            br.dots.push_back({r.timestamp, in, tip});
            br.times.push_back(r.timestamp);
            allTimes.push_back(r.timestamp);
        }
        all.push_back(br);
    }
    int64_t first = 0, last = 0;
    if (!timeExtent(allTimes, first, last)) return;

    const float width = ImGui::GetContentRegionAvail().x, labelW = 190.0f;
    ImGui::Spacing();
    for (const BizRow &br : all) {
        int64_t a = first, z = last;
        if (s.zoomTimeline) timeExtent(br.times, a, z);
        const std::string name = m.businessName(br.b->business);
        ImGui::PushID(br.b->business);
        gui::timelineRow("row", name, br.dots, a, z, br.b->maxInWindow >= 2, br.b->windowStart, br.b->windowEnd,
                         labelW, width);
        if (ImGui::IsItemHovered() && ImGui::GetIO().MousePos.x < ImGui::GetItemRectMin().x + labelW)
            ImGui::SetTooltip("%s\n%d member reviews, stars mean %.2f (sd %.2f)\nmax %d in one window", name.c_str(),
                              br.b->reviewCount, br.b->meanStars, br.b->starsStdDev, br.b->maxInWindow);
        if (s.zoomTimeline) gui::timelineAxis(a, z, labelW, width);
        ImGui::PopID();
    }
    if (!s.zoomTimeline) {
        gui::timelineAxis(first, last, labelW, width);
        ImGui::TextDisabled("Shared time axis: %s to %s (%s).", gui::formatDate(first).c_str(),
                            gui::formatDate(last).c_str(), gui::formatSpan(last - first).c_str());
    }
}

void drawReviews(const UiState &s, size_t gi, const SuspiciousGroup &g) {
    const AnalysisModel &m = s.model;
    ImGui::TextDisabled("Wine dot = inside the densest %s window. Dates are as in the CSV.",
                        gui::formatSpan(g.windowSeconds).c_str());
    for (const BusinessSignal &b : g.businesses) {
        const std::string name = m.businessName(b.business);
        ImGui::PushID(b.business);
        const bool open = ImGui::TreeNodeEx("biz", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth,
                                            "%s    %d reviews, stars mean %.2f sd %.2f, max %d in one window",
                                            name.c_str(), b.reviewCount, b.meanStars, b.starsStdDev, b.maxInWindow);
        if (open) {
            if (ImGui::BeginTable("mr", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 14.0f);
                ImGui::TableSetupColumn("Reviewer");
                ImGui::TableSetupColumn("Stars");
                ImGui::TableSetupColumn("Date");
                ImGui::TableHeadersRow();
                for (const MemberReview &r : m.memberReviews(gi, b.business)) {
                    const bool inBurst =
                        b.maxInWindow >= 2 && r.timestamp >= b.windowStart && r.timestamp <= b.windowEnd;
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    if (inBurst) {
                        const ImVec2 p = ImGui::GetCursorScreenPos();
                        ImGui::GetWindowDrawList()->AddCircleFilled(
                            ImVec2(p.x + 5, p.y + ImGui::GetTextLineHeight() * 0.5f), 4.0f, gui::col::kAccent);
                    }
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(r.reviewer.c_str());
                    ImGui::TableNextColumn();
                    ImGui::Text("%.1f", r.stars);
                    ImGui::SameLine();
                    gui::meter(static_cast<float>(r.stars / 5.0), gui::col::kRating, ImVec2(50, 6));
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(r.date.c_str());
                }
                ImGui::EndTable();
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
}

void drawScoreTab(const UiState &s, const SuspiciousGroup &g) {
    const float h = 300.0f;
    const float w3 = cardWidth(3);

    // gauge
    beginCard("gauge", w3 * 0.75f, h);
    title(s, "Suspicion score");
    caption("Out of 100.");
    ImGui::Spacing();
    char score[32];
    std::snprintf(score, sizeof score, "%.1f", g.totalScore);
    const float d = std::min(200.0f, ImGui::GetContentRegionAvail().x);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (ImGui::GetContentRegionAvail().x - d) * 0.5f);
    gui::donutChart("gauge_d", s.fonts, {g.totalScore, 100.0 - g.totalScore}, {gui::col::kAccent, gui::col::rgb(0xE7D8C3)},
                    {"Score", "Below 100"}, score, "of 100", d, "points");
    endCard();
    ImGui::SameLine();

    // pie of the five components
    const std::vector<double> parts = partsOf(g);
    std::vector<std::string> names(kPartLabels.begin(), kPartLabels.end());
    donutCard(s, "parts_pie", "Where the points come from", "Each slice is one component's weighted points.",
              w3 * 1.25f - ImGui::GetStyle().ItemSpacing.x * 0.0f, h, parts, kPartColors, names, score, "points",
              "points", "%.1f", 190.0f);
    ImGui::SameLine();

    // reason and key facts
    beginCard("reason", 0, h);
    title(s, "Why it was flagged");
    ImGui::TextWrapped("%s", g.reason.c_str());
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::TextDisabled("Reviewers");
    ImGui::SameLine(200);
    ImGui::Text("%zu", g.candidate.reviewers.size());
    ImGui::TextDisabled("Shared businesses");
    ImGui::SameLine(200);
    ImGui::Text("%zu", g.candidate.sharedBusinesses.size());
    ImGui::TextDisabled("Average Jaccard");
    ImGui::SameLine(200);
    ImGui::Text("%.2f", g.candidate.avgJaccard);
    ImGui::TextDisabled("Businesses in a burst");
    ImGui::SameLine(200);
    ImGui::Text("%d of %zu", g.burstBusinesses, g.businesses.size());
    endCard();

    ImGui::Spacing();
    beginCard("parts_table", 0, 0);
    title(s, "Component values");
    caption("Each component is a value from 0 to 1. Points = value x weight x 100, and the points add up to the score.");
    const ScoreWeights w;
    const ScoreParts p = scoreParts(g, w);
    if (ImGui::BeginTable("parts", 4, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Component", ImGuiTableColumnFlags_WidthStretch, 1.6f);
        ImGui::TableSetupColumn("Value (0-1)", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn("Weight", ImGuiTableColumnFlags_WidthStretch, 0.8f);
        ImGui::TableSetupColumn("Points", ImGuiTableColumnFlags_WidthStretch, 0.8f);
        ImGui::TableHeadersRow();
        const double values[] = {g.timingScore, g.ratingScore, g.candidate.avgJaccard,
                                 sharedComponent(g.candidate.sharedBusinesses.size()),
                                 sizeComponent(g.candidate.reviewers.size())};
        const double weights[] = {w.timing, w.rating, w.jaccard, w.shared, w.size};
        const double points[] = {p.timing, p.rating, p.jaccard, p.shared, p.size};
        for (size_t i = 0; i < 5; ++i) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            gui::legend({kPartLabels[i].c_str()}, {kPartColors[i]});
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", values[i]);
            ImGui::SameLine();
            gui::meter(static_cast<float>(values[i]), kPartColors[i], ImVec2(160, 7));
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", weights[i]);
            ImGui::TableNextColumn();
            ImGui::Text("%.1f", points[i]);
        }
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushFont(s.fonts.bold);
        ImGui::TextUnformatted("Total");
        ImGui::TableNextColumn();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted("1.00");
        ImGui::TableNextColumn();
        ImGui::Text("%.1f", p.total());
        ImGui::PopFont();
        ImGui::EndTable();
    }
    endCard();
}

void drawRatingsTab(const UiState &s, size_t gi, const SuspiciousGroup &g) {
    const AnalysisModel &m = s.model;
    std::vector<double> stars;
    int inWindow = 0, total = 0;
    for (const BusinessSignal &b : g.businesses)
        for (const MemberReview &r : m.memberReviews(gi, b.business)) {
            stars.push_back(r.stars);
            ++total;
            if (b.maxInWindow >= 2 && r.timestamp >= b.windowStart && r.timestamp <= b.windowEnd) ++inWindow;
        }

    const float h = 290.0f, w = cardWidth(2);
    beginCard("stars", w, h);
    title(s, "Stars given by members");
    caption("All member reviews of the shared businesses (%d reviews).", total);
    const std::vector<std::string> labels = {"1 star", "2", "3", "4", "5 stars"};
    gui::barChart("starsbar", starCounts(stars), labels, "Stars", "reviews",
                  ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y));
    endCard();
    ImGui::SameLine();
    char in[32];
    std::snprintf(in, sizeof in, "%d", inWindow);
    char text[160];
    std::snprintf(text, sizeof text, "Member reviews inside the densest %s window of their business.",
                  gui::formatSpan(g.windowSeconds).c_str());
    donutCard(s, "inwin", "Reviews posted together", text, 0, h,
              {static_cast<double>(inWindow), static_cast<double>(total - inWindow)}, {gui::col::kRating, kDotGrey},
              {"Inside the window", "Outside"}, in, "inside", "reviews", "%.0f");

    ImGui::Spacing();
    beginCard("reviews", 0, std::max(150.0f, ImGui::GetContentRegionAvail().y));
    ImGui::BeginChild("reviewsScroll", ImVec2(0, 0));
    title(s, "Each member's rating and date, per shared business");
    drawReviews(s, gi, g);
    ImGui::EndChild();
    endCard();
}

void drawReviewersTab(const UiState &s, size_t gi, const SuspiciousGroup &g) {
    const AnalysisModel &m = s.model;
    struct Stat {
        int reviews = 0, inWindow = 0;
        double starSum = 0.0;
    };
    std::map<std::string, Stat> stats;
    for (const BusinessSignal &b : g.businesses)
        for (const MemberReview &r : m.memberReviews(gi, b.business)) {
            Stat &st = stats[r.reviewer];
            ++st.reviews;
            st.starSum += r.stars;
            if (b.maxInWindow >= 2 && r.timestamp >= b.windowStart && r.timestamp <= b.windowEnd) ++st.inWindow;
        }
    caption("The group's reviewers (anonymous Yelp IDs, or generator IDs for synthetic data) and their reviews of the "
            "%zu shared businesses.",
            g.businesses.size());
    if (!ImGui::BeginTable("reviewers", 5,
                           ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY |
                               ImGuiTableFlags_SizingStretchProp))
        return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Reviewer", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("Shared businesses reviewed", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("Mean stars", ImGuiTableColumnFlags_WidthStretch, 1.6f);
    ImGui::TableSetupColumn("Inside a window", ImGuiTableColumnFlags_WidthStretch, 1.2f);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch, 0.5f);
    ImGui::TableHeadersRow();
    for (int id : g.candidate.reviewers) {
        const std::string name = m.reviewerName(id);
        const Stat &st = stats[name];
        ImGui::TableNextRow(0, ImGui::GetTextLineHeight() + 10);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(name.c_str());
        ImGui::TableNextColumn();
        ImGui::Text("%d of %zu", st.reviews, g.businesses.size());
        ImGui::SameLine();
        gui::meter(g.businesses.empty() ? 0.0f : static_cast<float>(st.reviews) / g.businesses.size(),
                   gui::col::kJaccard, ImVec2(90, 7));
        ImGui::TableNextColumn();
        const double mean = st.reviews ? st.starSum / st.reviews : 0.0;
        ImGui::Text("%.1f", mean);
        ImGui::SameLine();
        gui::meter(static_cast<float>(mean / 5.0), gui::col::kRating, ImVec2(90, 7));
        ImGui::TableNextColumn();
        ImGui::Text("%d", st.inWindow);
        ImGui::TableNextColumn();
    }
    ImGui::EndTable();
}

// Node graph of one group: either the reviewers as a network (an edge for
// every pair that shares a business; solid when the pair is a similarity edge),
// or the reviewer-business graph (an edge for every member review).
void drawNetworkTab(UiState &s, size_t gi, const SuspiciousGroup &g) {
    const AnalysisModel &m = s.model;
    static int mode = 0;
    ImGui::RadioButton("Reviewer network", &mode, 0);
    ImGui::SameLine(0, 20);
    ImGui::RadioButton("Reviewers and businesses", &mode, 1);
    ImGui::SameLine(0, 30);
    ImGui::TextDisabled("Hover a node or a line for details.");

    const std::vector<int> &members = g.candidate.reviewers;
    std::map<int, int> nodeOf;  // reviewer ID -> node index
    for (size_t i = 0; i < members.size(); ++i) nodeOf[members[i]] = static_cast<int>(i);
    const float pi = 3.14159265f;
    const float h = ImGui::GetContentRegionAvail().y;
    const float graphW = ImGui::GetContentRegionAvail().x * 0.64f;

    if (mode == 0) {
        const std::vector<ReviewerEdge> pairs = m.memberPairs(gi);
        std::vector<gui::NetNode> nodes;
        std::vector<int> degree(members.size(), 0);
        for (const ReviewerEdge &e : pairs)
            if (e.shared >= 2 && e.jaccard >= m.params().minJaccard) {
                ++degree[static_cast<size_t>(nodeOf[e.a])];
                ++degree[static_cast<size_t>(nodeOf[e.b])];
            }
        const size_t n = members.size();
        for (size_t i = 0; i < n; ++i) {
            gui::NetNode node;
            const float ang = -pi * 0.5f + 2.0f * pi * static_cast<float>(i) / static_cast<float>(n);
            node.x = 0.5f + 0.5f * std::cos(ang);
            node.y = 0.5f + 0.5f * std::sin(ang);
            node.text = std::to_string(i + 1);
            node.label = m.reviewerName(members[i]);
            if (node.label.size() > 12) node.label = node.label.substr(0, 11) + "..";
            node.tooltip = m.reviewerName(members[i]) + "\n" + std::to_string(degree[i]) + " similarity edge(s) in this group";
            node.color = gui::col::kAccent;
            node.radius = 17.0f;
            node.side = node.y < 0.25f   ? gui::LabelSide::Above
                        : node.y > 0.75f ? gui::LabelSide::Below
                        : node.x < 0.5f  ? gui::LabelSide::Left
                                         : gui::LabelSide::Right;
            nodes.push_back(node);
        }
        std::vector<gui::NetEdge> edges;
        for (const ReviewerEdge &e : pairs) {
            gui::NetEdge ed;
            ed.a = nodeOf[e.a];
            ed.b = nodeOf[e.b];
            const bool isEdge = e.shared >= 2 && e.jaccard >= m.params().minJaccard;
            ed.color = isEdge ? gui::col::kAccent : gui::col::rgb(0xA8957C);
            ed.thickness = isEdge ? 1.0f + 2.5f * static_cast<float>(e.jaccard) : 1.2f;
            ed.dashed = !isEdge;
            char tip[160];
            std::snprintf(tip, sizeof tip, "%d - %d\n%d shared businesses, Jaccard %.2f\n%s", ed.a + 1, ed.b + 1,
                          e.shared, e.jaccard, isEdge ? "similarity edge" : "overlap below the edge rule");
            ed.tooltip = tip;
            edges.push_back(ed);
        }
        beginCard("net", graphW, h);
        title(s, "Reviewer network");
        caption("Each node is a member. A solid line is a similarity edge (at least 2 shared businesses and Jaccard "
                ">= %.2f); thicker means higher Jaccard. A dashed line is a smaller overlap.",
                m.params().minJaccard);
        gui::networkGraph("netg", nodes, edges, ImGui::GetContentRegionAvail());
        endCard();
        ImGui::SameLine();
        beginCard("pairs", 0, h);
        title(s, "Pairs");
        caption("%zu members, %zu pair(s) that share a business.", n, pairs.size());
        if (ImGui::BeginTable("pairsT", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH)) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("Pair");
            ImGui::TableSetupColumn("Shared");
            ImGui::TableSetupColumn("Jaccard");
            ImGui::TableSetupColumn("Edge");
            ImGui::TableHeadersRow();
            for (const ReviewerEdge &e : pairs) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%d - %d", nodeOf[e.a] + 1, nodeOf[e.b] + 1);
                ImGui::TableNextColumn();
                ImGui::Text("%d", e.shared);
                ImGui::TableNextColumn();
                ImGui::Text("%.2f", e.jaccard);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(e.shared >= 2 && e.jaccard >= m.params().minJaccard ? "yes" : "no");
            }
            ImGui::EndTable();
        }
        endCard();
        return;
    }

    // reviewers on the left, shared businesses on the right
    std::vector<gui::NetNode> nodes;
    const size_t n = members.size(), nb = g.businesses.size();
    for (size_t i = 0; i < n; ++i) {
        gui::NetNode node;
        node.x = 0.0f;
        node.y = n > 1 ? static_cast<float>(i) / static_cast<float>(n - 1) : 0.5f;
        node.text = std::to_string(i + 1);
        node.label = m.reviewerName(members[i]);
        if (node.label.size() > 12) node.label = node.label.substr(0, 11) + "..";
        node.tooltip = m.reviewerName(members[i]);
        node.color = gui::col::kAccent;
        node.radius = 14.0f;
        node.side = gui::LabelSide::Left;
        nodes.push_back(node);
    }
    std::vector<gui::NetEdge> edges;
    int inWindow = 0, total = 0;
    for (size_t k = 0; k < nb; ++k) {
        const BusinessSignal &b = g.businesses[k];
        gui::NetNode node;
        node.x = 1.0f;
        node.y = nb > 1 ? static_cast<float>(k) / static_cast<float>(nb - 1) : 0.5f;
        node.label = m.businessName(b.business);
        if (node.label.size() > 12) node.label = node.label.substr(0, 11) + "..";
        char tip[200];
        std::snprintf(tip, sizeof tip, "%s\n%d member reviews, stars mean %.2f\nmax %d in one window",
                      m.businessName(b.business).c_str(), b.reviewCount, b.meanStars, b.maxInWindow);
        node.tooltip = tip;
        node.color = gui::col::kShared;
        node.radius = 12.0f;
        node.side = gui::LabelSide::Right;
        const int bi = static_cast<int>(nodes.size());
        nodes.push_back(node);
        for (const MemberReview &r : m.memberReviews(gi, b.business)) {
            int ri = -1;
            for (size_t i = 0; i < n; ++i)
                if (m.reviewerName(members[i]) == r.reviewer) ri = static_cast<int>(i);
            if (ri < 0) continue;
            const bool in = b.maxInWindow >= 2 && r.timestamp >= b.windowStart && r.timestamp <= b.windowEnd;
            gui::NetEdge ed;
            ed.a = ri;
            ed.b = bi;
            ed.color = in ? gui::col::kRating : gui::col::rgb(0xA8957C);
            ed.thickness = in ? 2.5f : 1.3f;
            char etip[200];
            std::snprintf(etip, sizeof etip, "%s reviewed it\n%.1f stars, %s%s", r.reviewer.c_str(), r.stars,
                          r.date.c_str(), in ? "\ninside the densest window" : "");
            ed.tooltip = etip;
            edges.push_back(ed);
            ++total;
            if (in) ++inWindow;
        }
    }
    beginCard("bip", 0, h);
    title(s, "Reviewers and businesses");
    caption("The part of the bipartite graph this group comes from: members on the left, shared businesses on the "
            "right, one line per review. %d of %d reviews (rose lines) fall inside the densest window of their "
            "business.",
            inWindow, total);
    gui::legend({"Member", "Shared business", "Review inside the window", "Other review"},
                {gui::col::kAccent, gui::col::kShared, gui::col::kRating, gui::col::rgb(0xA8957C)});
    ImVec2 area = ImGui::GetContentRegionAvail();
    const float w = std::min(area.x, 760.0f);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (area.x - w) * 0.5f);
    gui::networkGraph("bipg", nodes, edges, ImVec2(w, area.y));
    endCard();
}

void drawDetails(UiState &s) {
    const AnalysisModel &m = s.model;
    if (!m.loaded() || s.selectedRank < 0 || s.selectedRank >= static_cast<int>(m.ranked().size())) {
        ImGui::TextDisabled("Select a group in the Ranked groups tab.");
        return;
    }
    const size_t gi = m.ranked()[static_cast<size_t>(s.selectedRank)];
    const SuspiciousGroup &g = m.groups()[gi];

    // header: previous / next, group, rank
    if (ImGui::Button("< Previous")) select(s, s.selectedRank - 1);
    ImGui::SameLine();
    if (ImGui::Button("Next >")) select(s, s.selectedRank + 1);
    ImGui::SameLine(0, 20);
    const float y = ImGui::GetCursorPosY();
    ImGui::SetCursorPosY(y - (s.fonts.title->FontSize - ImGui::GetFrameHeight()) * 0.5f);
    ImGui::PushFont(s.fonts.title);
    ImGui::Text("Group %zu", gi + 1);
    ImGui::PopFont();
    ImGui::SameLine(0, 14);
    ImGui::SetCursorPosY(y + ImGui::GetStyle().FramePadding.y);
    ImGui::TextDisabled("rank %d of %zu  |  %s data  |  score %.1f", s.selectedRank + 1, m.ranked().size(),
                        dataKindLabel(m.kind()), g.totalScore);
    ImGui::Spacing();

    if (ImGui::BeginTabBar("detailTabs")) {
        if (ImGui::BeginTabItem("Score")) {
            drawScoreTab(s, g);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Timeline")) {
            beginCard("timeline", 0, ImGui::GetContentRegionAvail().y);
            ImGui::BeginChild("tlScroll", ImVec2(0, 0));
            title(s, "When the members posted");
            drawTimeline(s, gi, g);
            ImGui::EndChild();
            endCard();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Ratings")) {
            drawRatingsTab(s, gi, g);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Network")) {
            drawNetworkTab(s, gi, g);
            ImGui::EndTabItem();
        }
        char tab[48];
        std::snprintf(tab, sizeof tab, "Reviewers (%zu)###reviewers", g.candidate.reviewers.size());
        if (ImGui::BeginTabItem(tab)) {
            drawReviewersTab(s, gi, g);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

// ---------------------------------------------------------------- Compare groups tab

void drawCompare(UiState &s) {
    const AnalysisModel &m = s.model;
    const int n = std::min(kChartTopN, static_cast<int>(m.ranked().size()));
    std::vector<gui::StackedRow> rows;
    std::vector<double> sums(5, 0.0);
    for (int r = 0; r < n; ++r) {
        const size_t gi = m.ranked()[static_cast<size_t>(r)];
        char label[48];
        std::snprintf(label, sizeof label, "#%d  G%zu", r + 1, gi + 1);
        rows.push_back({label, partsOf(m.groups()[gi])});
        for (size_t k = 0; k < 5; ++k) sums[k] += rows.back().parts[k];
    }

    const float h = ImGui::GetContentRegionAvail().y;
    const float wLeft = ImGui::GetContentRegionAvail().x * 0.64f;
    beginCard("bars", wLeft, h);
    char heading[96];
    std::snprintf(heading, sizeof heading, "Top %d groups: where the points come from", n);
    title(s, heading);
    caption("Each bar is one group's score split into its five weighted components. Hover for the numbers, click a "
            "bar to open that group.");
    gui::legend(kPartNames, kPartColors);
    ImGui::Spacing();
    const float rowH = std::max(22.0f, std::min(34.0f, (ImGui::GetContentRegionAvail().y - 30.0f) / std::max(1, n)));
    const int clicked = gui::stackedBars("top", rows, kPartNames, kPartColors, 100.0,
                                         s.selectedRank < n ? s.selectedRank : -1, rowH,
                                         ImGui::GetContentRegionAvail().x);
    if (clicked >= 0) {
        select(s, clicked);
        s.openTab = kDetails;
    }
    endCard();
    ImGui::SameLine();

    beginCard("mix", 0, h);
    char text[160];
    std::snprintf(text, sizeof text,
                  "Share of all points in the top %d groups by component. It shows which signals drive the ranking.",
                  n);
    title(s, "What drives the top groups");
    caption("%s", text);
    ImGui::Spacing();
    std::vector<double> avg = sums;
    for (double &v : avg) v = n > 0 ? v / n : 0.0;
    double mean = 0.0;
    for (double v : avg) mean += v;
    char centre[32];
    std::snprintf(centre, sizeof centre, "%.1f", mean);
    const float d = std::min(230.0f, ImGui::GetContentRegionAvail().x);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (ImGui::GetContentRegionAvail().x - d) * 0.5f);
    std::vector<std::string> names(kPartLabels.begin(), kPartLabels.end());
    const int hover = gui::donutChart("mix_d", s.fonts, avg, kPartColors, names, centre, "mean score", d,
                                      "points per group on average");
    ImGui::Spacing();
    caption("Average points per group:");
    gui::legendList(names, kPartColors, avg, "%.1f", hover);
    endCard();
}

// ---------------------------------------------------------------- How scoring works tab

void drawHowItWorks(const UiState &s) {
    const ScoreWeights w;
    const float h = ImGui::GetContentRegionAvail().y;
    beginCard("weights", ImGui::GetContentRegionAvail().x * 0.4f, h);
    title(s, "Score weights");
    caption("Each component is a value from 0 to 1. The score is 100 x the weighted sum, so it runs from 0 to 100.");
    ImGui::Spacing();
    const std::vector<double> weights = {w.timing * 100, w.rating * 100, w.jaccard * 100, w.shared * 100,
                                         w.size * 100};
    std::vector<std::string> names(kPartLabels.begin(), kPartLabels.end());
    const float d = std::min(240.0f, ImGui::GetContentRegionAvail().x);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (ImGui::GetContentRegionAvail().x - d) * 0.5f);
    const int hover = gui::donutChart("weights_d", s.fonts, weights, kPartColors, names, "100", "points max", d,
                                      "points max");
    ImGui::Spacing();
    gui::legendList(names, kPartColors, weights, "%.0f pts", hover);
    endCard();
    ImGui::SameLine();

    beginCard("explain", 0, h);
    ImGui::BeginChild("explainScroll", ImVec2(0, 0));
    title(s, "What each component measures");
    ImGui::Spacing();
    struct Item {
        const char *head, *body;
    };
    const Item items[] = {
        {"Timing (sliding window), 35 points",
         "For each shared business, the members' review times are sorted and a window (24 h by default) slides over "
         "them. The value is the share of members' reviews inside the densest window, averaged over the shared "
         "businesses (counted only when at least 2 members fall inside one window)."},
        {"Rating similarity, 20 points",
         "1 minus the standard deviation of the members' stars divided by 2, averaged over the shared businesses. "
         "Identical stars give 1."},
        {"Average Jaccard, 15 points",
         "How much the members' sets of reviewed businesses overlap: shared businesses divided by all businesses "
         "either reviewer reviewed, averaged over the group's edges."},
        {"Shared businesses, 15 points", "2 shared businesses (the minimum for an edge) give 0, 6 or more give 1."},
        {"Group size, 15 points", "A pair gives 0 because pairs often happen by chance; 8 or more reviewers give 1."},
    };
    for (size_t i = 0; i < 5; ++i) {
        gui::legend({items[i].head}, {kPartColors[i]});
        ImGui::Indent(22);
        caption("%s", items[i].body);
        ImGui::Unindent(22);
        ImGui::Spacing();
    }
    ImGui::Separator();
    ImGui::Spacing();
    title(s, "How groups are found");
    caption("Reviews are loaded into a bipartite reviewer-business graph. Two reviewers are linked when they share at "
            "least 2 businesses and their Jaccard similarity is at least minJaccard (0.7 by default). Candidate groups "
            "are the connected components (DSU, checked against BFS). Every group is scored and a min-heap keeps the "
            "top k.");
    ImGui::Spacing();
    title(s, "How to read the results");
    caption("A high score means the group's behaviour looks coordinated: the same businesses, similar stars, posted "
            "close together. It is a reason to look closer, not a verdict. The real Yelp data has no fraud labels; "
            "precision and recall are measured on synthetic rings only (see the evaluate program).");
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, gui::toVec4(gui::col::kDisclaimer));
    ImGui::TextWrapped("%s", kDisclaimer);
    ImGui::PopStyleColor();
    ImGui::EndChild();
    endCard();
}

// ---------------------------------------------------------------- main loop

// Up and down arrows move the selection (when no text box has focus); Enter
// opens the selected group.
void handleKeys(UiState &s, int currentTab) {
    if (ImGui::GetIO().WantTextInput) return;
    if (currentTab != kRanked && currentTab != kDetails) return;
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) select(s, s.selectedRank + 1);
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) select(s, s.selectedRank - 1);
    if (currentTab == kRanked && (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)))
        s.openTab = kDetails;
}

void drawTabs(UiState &s) {
    static int currentTab = kOverview;
    handleKeys(s, currentTab);
    const int open = s.openTab;
    s.openTab = -1;
    if (!ImGui::BeginTabBar("mainTabs")) return;
    char ranked[48], details[64];
    std::snprintf(ranked, sizeof ranked, "   Ranked groups (%zu)   ###ranked", s.model.ranked().size());
    if (s.selectedRank >= 0 && s.selectedRank < static_cast<int>(s.model.ranked().size()))
        std::snprintf(details, sizeof details, "   Group details: G%zu   ###details",
                      s.model.ranked()[static_cast<size_t>(s.selectedRank)] + 1);
    else
        std::snprintf(details, sizeof details, "   Group details   ###details");
    const char *labels[kTabCount] = {"   Overview   ", ranked, details, "   Compare groups   ",
                                     "   How scoring works   "};
    for (int t = 0; t < kTabCount; ++t) {
        const ImGuiTabItemFlags flags = open == t ? ImGuiTabItemFlags_SetSelected : 0;
        if (ImGui::BeginTabItem(labels[t], nullptr, flags)) {
            currentTab = t;
            ImGui::Spacing();
            ImGui::BeginChild("tabBody", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
            if (!s.model.loaded() && t != kHowItWorks) ImGui::TextDisabled("No data loaded.");
            else if (t == kOverview) drawOverview(s);
            else if (t == kRanked) drawRanked(s);
            else if (t == kDetails) drawDetails(s);
            else if (t == kCompare) drawCompare(s);
            else drawHowItWorks(s);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
    }
    ImGui::EndTabBar();
}

void glfwError(int code, const char *description) {
    std::fprintf(stderr, "GLFW error %d: %s\n", code, description);
}

}  // namespace

int main(int argc, char **argv) {
    glfwSetErrorCallback(glfwError);
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    // 1500 x 940, or smaller so that it fits on a laptop screen
    int winW = 1500, winH = 940;
    if (const GLFWvidmode *mode = glfwGetVideoMode(glfwGetPrimaryMonitor())) {
        winW = std::min(winW, mode->width * 92 / 100);
        winH = std::min(winH, mode->height * 88 / 100);
    }
    GLFWwindow *window = glfwCreateWindow(winW, winH, "ReviewShield", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;  // do not write imgui.ini into the project
    gui::applyTheme();
    UiState s;
    s.fonts = gui::loadFonts();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    if (argc > 1) runModel(s, argv[1], kindForPath(argv[1]));
    else runModel(s, kRealPath, DataKind::Real);

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        const ImGuiViewport *vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::Begin("ReviewShield", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImGui::PushFont(s.fonts.body);
        drawHeader(s);
        drawControls(s);
        drawBanner(s);
        ImGui::Spacing();
        drawTabs(s);
        ImGui::PopFont();
        ImGui::End();

        ImGui::Render();
        int w = 0, h = 0;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.953f, 0.925f, 0.886f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
