# Design note: GUI

Author: Warisha Irshad (drafted with an AI assistant).

The GUI shows the same results as `rank_groups`: a ranked table and a detail view for the selected group. Every screen states that a ranked group is a **suspicious pattern, not proof of fraud**.

## 1. Library choice

Dear ImGui 1.90.1, using the GLFW window backend and the OpenGL 3 renderer.
- Dear ImGui is compiled from source (`third_party/imgui/`, unmodified, MIT licence; see `third_party/imgui/README_ReviewShield.md`). Nothing needs installing for it.
- GLFW comes from MSYS2 (`pacman -S --needed mingw-w64-ucrt-x86_64-glfw`) and is linked statically (`libglfw3.a`), like every other ReviewShield program (`-static`, see README).
- OpenGL and GDI are part of Windows (`-lopengl32 -lgdi32`).

## 2. Structure

| File | Role |
|---|---|
| `include/AnalysisModel.h`, `src/analysis_model.cpp` | No GUI code. Runs the pipeline (load, graph, edges, DSU groups, signals, score, min-heap top-k) and answers detail questions (members' reviews of one business, score breakdown). Tested by `tests/test_analysis_model.cpp`. |
| `src/gui_main.cpp` | Only drawing: window setup, controls, ranked table, detail view. |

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

Screenshots (Linux build, software OpenGL): `docs/screenshots/gui_real.png`, `docs/screenshots/gui_synthetic.png`.

## 4. Cost

Loading and analysing the real file takes about 0.1 s (see `docs/design_note_evaluation.md`), so a re-run blocks the window only briefly. Drawing the table touches only the top-k rows. The detail view looks up the selected group's reviews through `ReviewIndex` every frame. That is O(members × shared businesses) hash lookups, which is tiny for groups of at most 8 reviewers.

## 5. Checks done and not done

- Built and run on Linux (g++ 13, GLFW 3.3, Xvfb): real and synthetic views as in the screenshots.
- Cross-compiled for Windows with MinGW-w64 and `-static` against a static GLFW 3.3.10. It links, and the `.exe` needs only Windows system DLLs (OpenGL32, GDI32, USER32, SHELL32, KERNEL32 and the C runtime).
- **Not done:** running the `.exe` on Windows, and building with the MSYS2 UCRT64 g++ 14.2 and MSYS2's GLFW package (3.5.x). Both need to be checked on the team's PC.
