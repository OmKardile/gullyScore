// gscpp app — desktop entry (GLFW + ImGui OpenGL3 backend).
//
// Hosted under Xvfb for the screenshot harness; the same UI ships on Android
// via the NativeActivity + EGL entry in android_main.cpp.
#include "platform.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace gscpp {
bool load_fonts(ImGuiIO &io);
void install_theme();
void app_frame(GullyApp &app, UiState &ui);
} // namespace gscpp

using gscpp::ExtraType;
using gscpp::WicketType;

// ---- scenario helpers -------------------------------------------------------

static void pick_bowler(gscpp::GullyApp &app) {
    if (app.overlay != gscpp::Overlay::Bowler) return;
    if (app.live.has_value()) {
        auto el = app.live->eligible_bowlers();
        if (el.empty()) {
            auto squad = app.live->bowling_squad();
            if (!squad.empty()) app.live->set_bowler(squad[0]);
        } else {
            app.live->set_bowler(el[0].first);
        }
        app.overlay = gscpp::Overlay::None;
    }
}

static void ball(gscpp::GullyApp &app, int64_t runs, ExtraType extra, int64_t extra_runs) {
    app.record(runs, extra, extra_runs, std::nullopt);
    pick_bowler(app);
}

static void wicket(gscpp::GullyApp &app, WicketType wt, bool striker,
                   std::vector<size_t> fielders) {
    gscpp::WicketInput w;
    w.wicket_type = wt;
    w.dismissed_striker = striker;
    w.fielder_numbers = std::move(fielders);
    app.record(0, ExtraType::None, 0, w);
    pick_bowler(app);
}

static void setup_match(gscpp::GullyApp &app, gscpp::UiState &) {
    app.setup.team_a.name = "Shivaji Park Strikers";
    app.setup.team_a.players.clear();
    for (const char *n : {"Arjun", "Vikas", "Sumeet", "Imran", "Ravi", "Ganesh", "Kiran", "Sameer"})
        app.setup.team_a.players.push_back(n);
    app.setup.team_b.name = "Bandra Blasters";
    app.setup.team_b.players.clear();
    for (const char *n : {"Prakash", "Faizan", "Nilesh", "Sunil", "Ajinkya", "Zubin", "Harsh", "Om"})
        app.setup.team_b.players.push_back(n);
    app.setup.overs = 12;
    app.setup.players_per_side = 8;
    app.setup.ball_type = gscpp::BallType::Leather;
    app.start_match();
}

static void play_innings1(gscpp::GullyApp &app, gscpp::UiState &) {
    using ET = gscpp::ExtraType;
    for (int over = 0; over < 9; over++) {
        int pat[6] = {0, 1, 4, 0, 1, 2};
        for (int i = 0; i < 6; i++) ball(app, pat[i], ET::None, 0);
        if (over == 2) ball(app, 0, ET::Wide, 0);
        if (over == 3) ball(app, 0, ET::LegBye, 1);
        if (over == 4) wicket(app, WicketType::Caught, true, {3});
        if (over == 6) ball(app, 6, ET::None, 0);
        if (over == 7) wicket(app, WicketType::Bowled, false, {});
    }
}

static void live_state(gscpp::GullyApp &app, gscpp::UiState &) {
    ball(app, 0, ExtraType::NoBall, 0); // free hit shows
}

static void wicket_dialog(gscpp::GullyApp &app, gscpp::UiState &ui) {
    ui.wicket_type_idx = 1; // Caught
    ui.dismissed_striker = true;
    ui.runs_completed = 1;
    app.overlay = gscpp::Overlay::Wicket;
}

static void scorecard_tab(gscpp::GullyApp &app, gscpp::UiState &ui) {
    ui.tab = 1;
    app.overlay = gscpp::Overlay::None; // close the wicket popup
}

static void setup_tiny(gscpp::GullyApp &app, gscpp::UiState &) {
    app.setup.team_a.players.clear();
    for (const char *n : {"Arjun", "Vikas", "Sumeet"}) app.setup.team_a.players.push_back(n);
    app.setup.team_b.players.clear();
    for (const char *n : {"Prakash", "Faizan", "Sunil"}) app.setup.team_b.players.push_back(n);
    app.setup.overs = 2;
    app.setup.players_per_side = 3;
    app.start_match();
}

static void play_tiny(gscpp::GullyApp &app, gscpp::UiState &) {
    for (int i = 0; i < 24; i++) {
        int over = i / 6;
        ball(app, over < 2 ? 1 : 4, ExtraType::None, 0);
        if (app.live.has_value() && app.live->winner.has_value()) break;
    }
}

int main(int argc, char **argv) {
    bool shots = getenv("SHOTS_OUT") != nullptr;

    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow *win = glfwCreateWindow(412, 960, "GullyScore", nullptr, nullptr);
    if (!win) return 1;
    glfwMakeContextCurrent(win);
    glfwSwapInterval(shots ? 0 : 1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    gscpp::load_fonts(io);
    if (getenv("NO_THEME") == nullptr) gscpp::install_theme();
    ImGui_ImplGlfw_InitForOpenGL(win, true);
    ImGui_ImplOpenGL3_Init();

    gscpp::GullyApp app;
    gscpp::UiState ui;

    // A flat action list: mutations run one per frame (settling), snaps
    // capture after settle frames via ffmpeg x11grab.
    struct Action {
        bool is_snap;
        const char *name;
        void (*fn)(gscpp::GullyApp &, gscpp::UiState &);
    };
    std::vector<Action> actions;
    if (shots) {
        actions.push_back({true, "01-setup", nullptr});
        actions.push_back({false, nullptr, setup_match});
        actions.push_back({false, nullptr, play_innings1});
        actions.push_back({false, nullptr, live_state});
        actions.push_back({true, "02-live", nullptr});
        actions.push_back({false, nullptr, wicket_dialog});
        actions.push_back({true, "03-wicket", nullptr});
        actions.push_back({false, nullptr, scorecard_tab});
        actions.push_back({true, "04-scorecard", nullptr});
        actions.push_back({false, nullptr, setup_tiny});
        actions.push_back({false, nullptr, play_tiny});
        actions.push_back({true, "05-result", nullptr});
    }
    size_t act_i = 0;
    int settle = 0;
    std::string out_dir = shots ? getenv("SHOTS_OUT") : "";
    std::string sh_cmd = "ffmpeg -y -f x11grab -video_size 412x960 -i :99 -frames:v 1 -update 1 ";

    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // drive the scenario: one mutation per frame; snaps wait for settle
        if (shots && act_i < actions.size()) {
            const Action &a = actions[act_i];
            if (!a.is_snap) {
                a.fn(app, ui);
                act_i++;
                settle = 0;
            } else {
                settle++;
                if (settle > 6) {
                    std::string cmd = sh_cmd + out_dir + "/" + a.name + ".png";
                    cmd += " >/dev/null 2>&1";
                    int rc = system(cmd.c_str());
                    printf("capture %s: %s\n", a.name, rc == 0 ? "ok" : "FAILED");
                    act_i++;
                    settle = 0;
                }
            }
        }

        gscpp::app_frame(app, ui);

        ImGui::Render();
        int dw, dh;
        glfwGetFramebufferSize(win, &dw, &dh);
        glViewport(0, 0, dw, dh);
        glClearColor(0.039f, 0.055f, 0.094f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(win);

        if (shots && act_i >= actions.size()) break;
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}
