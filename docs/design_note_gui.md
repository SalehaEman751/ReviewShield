# Design note: GUI

Author: Warisha Irshad (drafted with an AI assistant).

The GUI shows the same results as `rank_groups`, split into five tabs with charts: Overview, Ranked groups, Group details, Compare groups and How scoring works. Every screen states that a ranked group is a **suspicious pattern, not proof of fraud**.

## 1. Library choice

Dear ImGui 1.90.1, using the GLFW window backend and the OpenGL 3 renderer.
- Dear ImGui is compiled from source (`third_party/imgui/`, unmodified, MIT licence; see `third_party/imgui/README_ReviewShield.md`). Nothing needs installing for it.
- GLFW comes from MSYS2 (`pacman -S --needed mingw-w64-ucrt-x86_64-glfw`) and is linked statically (`libglfw3.a`), like every other ReviewShield program (`-static`, see README).
- OpenGL and GDI are part of Windows (`-lopengl32 -lgdi32`).

## 2. Structure

| File | Role |
|---|---|
| `include/AnalysisModel.h`, `src/analysis_model.cpp` | No GUI code. Runs the pipeline (load, graph, edges, DSU groups, signals, score, min-heap top-k) and answers detail questions (members' reviews of one business, score breakdown, member pairs with shared count and Jaccard for the network view). Tested by `tests/test_analysis_model.cpp`. |
| `include/ChartData.h`, `src/chart_data.cpp` | No GUI code. The numbers behind the charts: score histogram, group-size counts, score bands, burst and star counts, top-k cutoff, time extent. Tested by `tests/test_chart_data.cpp`. |
| `include/GuiCharts.h`, `src/gui_charts.cpp` | Theme, fonts and chart widgets (stat tile, meter, donut/pie, legend, histogram, bar chart, stacked bars, timeline, node graph), drawn with Dear ImGui's draw list. |
| `src/gui_main.cpp` | Layout: window setup, controls, the five tabs. |

Keeping the logic in `AnalysisModel` means everything the GUI shows is tested without opening a window, and the GUI uses exactly the same functions as the command-line programs. `group_id` matches `export_groups` and `rank_groups` for the same file and minJaccard.

Dear ImGui is "immediate mode": the whole screen is redrawn every frame from the model's data. There are no widget objects to keep in sync. Clicking a button calls `AnalysisModel::run` again.

## 3. What the screen shows

- **Controls:** load the real data or the synthetic data (separate runs), or type another CSV path. Sliders for the timing window (1 to 168 h), minJaccard (0 to 1) and top k (1 to 500), then "Re-run". "Defaults" resets them to 24 h, 0.7 and 50.
- **Banner:** "REAL DATA (Yelp subset). Exploratory only: there are no fraud labels." in amber, or "SYNTHETIC DATA. Planted rings made by tools/ring_generator, not real reviewers." in blue. Below it, row and graph counts, the settings used, and the disclaimer.
- **Ranked table (left):** rank, group_id, score, size, shared businesses, average Jaccard, timing score, rating score, and bursts (shared businesses with ≥ 2 members inside one window / shared businesses). Click a row to select it.
- **Detail view (right):**
  - Score and reason text.
  - Score breakdown: each component's value (0-1), weight and points, adding up to the score.
  - Reviewer IDs.
  - For each shared business: review count, mean and standard deviation of stars, and the largest number of member reviews in one window. Below that, each member's stars and date, oldest first. `*` marks reviews inside the densest window.

The GUI never reads `ground_truth.csv`. Precision and recall stay in the `evaluate` program.

Screenshots (Linux build, software OpenGL, DejaVu Sans) in `docs/screenshots/`: `gui_real.png` (Overview, real data), `gui_ranked.png`, `gui_details.png`, `gui_network.png` (real group 8), `gui_compare.png`, `gui_scoring.png`, and for synthetic group 1 `gui_synthetic.png` (timeline), `gui_ratings.png` and `gui_bipartite.png`. On Windows the font is Segoe UI, so text is slightly narrower.

## 3a. Tabs and charts

The first GUI put everything on one screen. It is now split into tabs so that each screen answers one question:

| Tab | Question | Charts |
|---|---|---|
| Overview | What did the run find? | 6 summary tiles; donuts of groups by score band (under 40, 40-60, 60+; 60 is the evaluation's flag threshold), by size (2, 3, 4, 5+) and with or without a timing burst; score histogram with the top-k cutoff |
| Ranked groups | Which groups rank highest? | The table, with score, timing and rating bars and a band marker. Double-click or Enter opens a group |
| Group details | Why is this group ranked here? | Sub-tabs: **Score** (gauge, pie of the five components' points, reason, component table), **Timeline** (one row per shared business, one dot per member review, densest window shaded; each business on its own axis by default, or one shared axis), **Ratings** (bar chart of the stars given, pie of reviews inside / outside the window, member tables), **Network** (node graph, below), **Reviewers** (reviews per member, mean stars, reviews inside a window) |
| Compare groups | What separates the top groups? | Top 15 as stacked bars of component points (click to open), and a pie of the average points per component |
| How scoring works | How is the score built? | Pie of the weights (35/20/15/15/15) and a plain explanation of each component |

No plotting library was added. Each chart reserves its area with `ImGui::InvisibleButton` (so it can be hovered and clicked) and draws arcs, rectangles, lines, circles and text with `ImDrawList`. A donut is drawn as one thick arc per slice, with a small gap between slices. This keeps Dear ImGui unmodified.

**Node graph (Network sub-tab).** Two views of the selected group:
- *Reviewer network:* members on a circle, numbered. Every pair that shares at least one business gets a line, from `AnalysisModel::memberPairs` (set intersection of the two members' business sets, then `jaccardFromCounts`). A solid line is a real similarity edge (at least 2 shared businesses and Jaccard >= minJaccard), thicker for higher Jaccard; a dashed line is a smaller overlap. A table beside it lists every pair. This shows why DSU put the members in one component: synthetic rings are complete graphs, while real groups are often only partly connected.
- *Reviewers and businesses:* the part of the bipartite graph the group comes from, members on the left and shared businesses on the right, one line per review, rose when the review is inside the densest window.
Hovering a node highlights its lines and shows its details; hovering a line shows the pair or review.

Colours: a wine and cream theme chosen by the team (#531B24 title band and node fill, #6A2931 accent, #C6B7A2 borders, #E7D8C3 controls, #F3ECE2 background). The five score components always use the same colours in the same order: wine #6A2931, rose #C97B84, teal #3E6B68, dusty blue #5B7FA3, sand #B08D57. Risk bands use olive (low), ochre (medium) and crimson (high). Group sizes use a wine ramp from dark to light. Every pie has a legend with values and percentages, and every chart has a hover tooltip, so colour is never the only cue. Pies have at most five slices.

Look: light rounded theme with a wine title band, Segoe UI 16 px (DejaVu Sans on Linux, built-in font if neither is found), bold title font for headings and big numbers. The window opens at 1500 x 940, or smaller to fit the screen; on a narrow window the sliders move to a second line and the donuts shrink.

## 4. Cost

Loading and analysing the real file takes about 0.1 s (see `docs/design_note_evaluation.md`), so a re-run blocks the window only briefly. Drawing the table touches only the top-k rows. The overview chart data is recomputed once per run, not per frame; the per-group charts use only the selected group's reviews. The detail view looks up the selected group's reviews through `ReviewIndex` every frame. That is O(members × shared businesses) hash lookups, which is tiny for groups of at most 8 reviewers.

## 5. Checks done and not done

- Built and run on Linux (g++ 13, GLFW 3.3, Xvfb): every tab and sub-tab with real and synthetic data, hover tooltips, double-click and chart clicks opening a group, and a 1366 x 768 screen.
- Cross-compiled for Windows with MinGW-w64 and `-static` against a static GLFW 3.3.10. It links, and the `.exe` needs only Windows system DLLs (OpenGL32, GDI32, USER32, SHELL32, KERNEL32 and the C runtime).
- **Not done:** running the `.exe` on Windows, and building with the MSYS2 UCRT64 g++ 14.2 and MSYS2's GLFW package (3.5.x). Both need to be checked on the team's PC.
