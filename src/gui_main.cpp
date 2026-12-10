// gui_main.cpp
// ReviewShield GUI (Dear ImGui + GLFW + OpenGL 3): a ranked table of
// suspicious groups and a detail view for the selected group.
// Run from the project root so that data/ paths work:
//   reviewshield_gui [review csv]
// With no argument it loads the real data. Real and synthetic data are always
// separate runs and are labelled on screen. Never reads ground_truth.csv.
// A ranked group is a suspicious pattern, NOT proof of fraud.

#include <cstdio>
#include <string>
#include <vector>

#include <GLFW/glfw3.h>

#include "AnalysisModel.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include "imgui.h"

namespace {

const char *kRealPath = "data/reviewshield_clean.csv";
const char *kSyntheticPath = "data/synthetic_rings.csv";
const char *kDisclaimer = "A ranked group is a suspicious pattern, not proof of fraud.";

struct UiState {
    AnalysisModel model;
    RunParams params;
    float windowHours = 24.0f;
    float minJaccard = 0.7f;
    int topK = 50;
    char pathBuf[512] = "";
    int selectedRank = 0;  // row in model.ranked(), -1 if none
};

DataKind kindForPath(const std::string &path) {
    if (path == kRealPath) return DataKind::Real;
    if (path == kSyntheticPath) return DataKind::Synthetic;
    return DataKind::Other;
}

void runModel(UiState &s, const std::string &path, DataKind kind) {
    s.params.windowHours = s.windowHours;
    s.params.minJaccard = s.minJaccard;
    s.params.topK = s.topK;
    s.model.run(path, kind, s.params);
    std::snprintf(s.pathBuf, sizeof s.pathBuf, "%s", path.c_str());
    s.selectedRank = s.model.ranked().empty() ? -1 : 0;
}

std::string formatHours(int64_t seconds) {
    char buf[64];
    const double h = static_cast<double>(seconds) / 3600.0;
    if (h < 1.0) std::snprintf(buf, sizeof buf, "%.0f min", h * 60.0);
    else std::snprintf(buf, sizeof buf, "%.1f h", h);
    return buf;
}

void drawControls(UiState &s) {
    if (ImGui::Button("Load real data")) runModel(s, kRealPath, DataKind::Real);
    ImGui::SameLine();
    if (ImGui::Button("Load synthetic data")) runModel(s, kSyntheticPath, DataKind::Synthetic);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(320);
    ImGui::InputText("##path", s.pathBuf, sizeof s.pathBuf);
    ImGui::SameLine();
    if (ImGui::Button("Load file")) runModel(s, s.pathBuf, kindForPath(s.pathBuf));

    ImGui::SetNextItemWidth(200);
    ImGui::SliderFloat("Window (hours)", &s.windowHours, 1.0f, 168.0f, "%.0f");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(200);
    ImGui::SliderFloat("minJaccard", &s.minJaccard, 0.0f, 1.0f, "%.2f");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(200);
    ImGui::SliderInt("Top k", &s.topK, 1, 500);
    ImGui::SameLine();
    if (ImGui::Button("Re-run with these settings")) runModel(s, s.model.path(), s.model.kind());
    ImGui::SameLine();
    if (ImGui::Button("Defaults")) {
        s.windowHours = 24.0f;
        s.minJaccard = 0.7f;
        s.topK = 50;
    }
}

void drawBanner(const UiState &s) {
    const AnalysisModel &m = s.model;
    ImVec4 color = m.kind() == DataKind::Real        ? ImVec4(1.0f, 0.75f, 0.3f, 1.0f)
                   : m.kind() == DataKind::Synthetic ? ImVec4(0.45f, 0.75f, 1.0f, 1.0f)
                                                     : ImVec4(0.8f, 0.8f, 0.8f, 1.0f);
    ImGui::TextColored(color, "%s", dataKindBanner(m.kind()));
    if (!m.loaded()) {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Not loaded: %s", m.error().c_str());
        return;
    }
    ImGui::Text("%s  |  rows %ld (skipped %ld)  |  reviewers %d  |  businesses %d  |  edges %zu  |  groups %zu  |  "
                "showing top %zu  |  window %.0f h, minJaccard %.2f",
                m.path().c_str(), m.rowsRead(), m.rowsSkipped(), m.reviewerCount(), m.businessCount(),
                m.edgeCount(), m.groups().size(), m.ranked().size(), m.params().windowHours,
                m.params().minJaccard);
    ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.6f, 1.0f), "%s", kDisclaimer);
}

void drawRankedTable(UiState &s) {
    const AnalysisModel &m = s.model;
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
                                  ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit;
    if (!ImGui::BeginTable("ranked", 9, flags)) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    const char *heads[] = {"Rank", "Group", "Score", "Size", "Shared", "Jaccard", "Timing", "Rating", "Bursts"};
    for (const char *h : heads) ImGui::TableSetupColumn(h);
    ImGui::TableHeadersRow();

    for (size_t r = 0; r < m.ranked().size(); ++r) {
        const size_t gi = m.ranked()[r];
        const SuspiciousGroup &g = m.groups()[gi];
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        char label[32];
        std::snprintf(label, sizeof label, "%zu", r + 1);
        if (ImGui::Selectable(label, s.selectedRank == static_cast<int>(r), ImGuiSelectableFlags_SpanAllColumns))
            s.selectedRank = static_cast<int>(r);
        ImGui::TableNextColumn();
        ImGui::Text("%zu", gi + 1);
        ImGui::TableNextColumn();
        ImGui::Text("%.1f", g.totalScore);
        ImGui::TableNextColumn();
        ImGui::Text("%zu", g.candidate.reviewers.size());
        ImGui::TableNextColumn();
        ImGui::Text("%zu", g.candidate.sharedBusinesses.size());
        ImGui::TableNextColumn();
        ImGui::Text("%.2f", g.candidate.avgJaccard);
        ImGui::TableNextColumn();
        ImGui::Text("%.2f", g.timingScore);
        ImGui::TableNextColumn();
        ImGui::Text("%.2f", g.ratingScore);
        ImGui::TableNextColumn();
        ImGui::Text("%d/%zu", g.burstBusinesses, g.businesses.size());
    }
    ImGui::EndTable();
}

void drawDetails(const UiState &s) {
    const AnalysisModel &m = s.model;
    if (!m.loaded() || s.selectedRank < 0 || s.selectedRank >= static_cast<int>(m.ranked().size())) {
        ImGui::TextUnformatted("Select a group in the table.");
        return;
    }
    const size_t gi = m.ranked()[static_cast<size_t>(s.selectedRank)];
    const SuspiciousGroup &g = m.groups()[gi];

    ImGui::Text("Group %zu  (rank %d, %s data)", gi + 1, s.selectedRank + 1, dataKindLabel(m.kind()));
    ImGui::Text("Suspicion score: %.1f / 100", g.totalScore);
    ImGui::Separator();
    ImGui::TextWrapped("Reason: %s", g.reason.c_str());
    ImGui::Separator();

    // Score breakdown
    ScoreWeights w;
    ScoreParts p = scoreParts(g, w);
    if (ImGui::BeginTable("parts", 4, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("Component");
        ImGui::TableSetupColumn("Value (0-1)");
        ImGui::TableSetupColumn("Weight");
        ImGui::TableSetupColumn("Points");
        ImGui::TableHeadersRow();
        struct Row { const char *name; double value, weight, points; };
        const Row rows[] = {
            {"Timing (sliding window)", g.timingScore, w.timing, p.timing},
            {"Rating similarity", g.ratingScore, w.rating, p.rating},
            {"Average Jaccard", g.candidate.avgJaccard, w.jaccard, p.jaccard},
            {"Shared businesses", sharedComponent(g.candidate.sharedBusinesses.size()), w.shared, p.shared},
            {"Group size", sizeComponent(g.candidate.reviewers.size()), w.size, p.size}};
        for (const Row &r : rows) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(r.name);
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", r.value);
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", r.weight);
            ImGui::TableNextColumn();
            ImGui::Text("%.1f", r.points);
        }
        ImGui::EndTable();
    }

    ImGui::Separator();
    if (ImGui::CollapsingHeader("Reviewers", ImGuiTreeNodeFlags_DefaultOpen)) {
        for (int id : g.candidate.reviewers) ImGui::BulletText("%s", m.reviewerName(id).c_str());
    }

    if (ImGui::CollapsingHeader("Shared businesses (ratings and dates)", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::TextWrapped("* = inside the densest %s window for that business (shown when at least 2 members "
                           "posted inside one window). Dates are as in the CSV.",
                           formatHours(g.windowSeconds).c_str());
        for (const BusinessSignal &b : g.businesses) {
            const std::string name = m.businessName(b.business);
            ImGui::PushID(b.business);
            const bool open = ImGui::TreeNodeEx(
                "biz", ImGuiTreeNodeFlags_DefaultOpen, "%s  |  %d reviews, stars mean %.2f sd %.2f  |  max %d in one window",
                name.c_str(), b.reviewCount, b.meanStars, b.starsStdDev, b.maxInWindow);
            if (open) {
                if (ImGui::BeginTable("mr", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
                    ImGui::TableSetupColumn("");
                    ImGui::TableSetupColumn("Reviewer");
                    ImGui::TableSetupColumn("Stars");
                    ImGui::TableSetupColumn("Date");
                    ImGui::TableHeadersRow();
                    for (const MemberReview &r : m.memberReviews(gi, b.business)) {
                        const bool inBurst =
                            b.maxInWindow >= 2 && r.timestamp >= b.windowStart && r.timestamp <= b.windowEnd;
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(inBurst ? "*" : "");
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(r.reviewer.c_str());
                        ImGui::TableNextColumn();
                        ImGui::Text("%.1f", r.stars);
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
    ImGui::Separator();
    ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.6f, 1.0f), "%s", kDisclaimer);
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
    GLFWwindow *window = glfwCreateWindow(1400, 860, "ReviewShield", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;  // do not write imgui.ini into the project
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    UiState s;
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
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        drawControls(s);
        drawBanner(s);
        ImGui::Separator();

        const float leftWidth = ImGui::GetContentRegionAvail().x * 0.48f;
        ImGui::BeginChild("table", ImVec2(leftWidth, 0), ImGuiChildFlags_Border);
        if (s.model.loaded()) drawRankedTable(s);
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("details", ImVec2(0, 0), ImGuiChildFlags_Border);
        drawDetails(s);
        ImGui::EndChild();
        ImGui::End();

        ImGui::Render();
        int w = 0, h = 0;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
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
