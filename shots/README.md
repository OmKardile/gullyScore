# Screenshots

Version-respective captures of the GullyScore app lineages, one folder per
released version:

- `v1.0.0-cpp/` — the C++ 1.0.0 build (Dear ImGui + OpenGL ES 3,
  NativeActivity). Captured from the desktop GLFW binary (the same
  engine/UI code the APK runs) at the phone viewport 412x960 via the
  built-in Xvfb screenshot harness
  (`SHOTS_OUT=... ./cpp/build/gs_app` in `rust-anything-lab/`):
  `01-setup` new-match setup, `02-live` live scoring with run pad,
  `03-wicket` wicket dialog, `04-scorecard` zebra scorecard,
  `05-result` result banner.
