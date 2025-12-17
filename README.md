- **Install Qt and CMake**

  - Ubuntu: `sudo apt install qtbase5-dev qttools5-dev qttools5-dev-tools cmake g++`
  - Windows: install Qt with the Qt installer + make sure `qmake`/`cmake` available (or use Qt Creator).
  - macOS: use Homebrew: `brew install qt` and follow Qt suggestions.

- **Project layout**

  Put files in this structure:

  <pre class="overflow-visible! px-0!" data-start="16348" data-end="16552"><div class="contain-inline-size rounded-2xl corner-superellipse/1.1 relative bg-token-sidebar-surface-primary"><div class="sticky top-9"><div class="absolute end-0 bottom-0 flex h-9 items-center pe-2"><div class="bg-token-bg-elevated-secondary text-token-text-secondary flex items-center gap-4 rounded-sm px-2 font-sans text-xs"></div></div></div><div class="overflow-y-auto p-4" dir="ltr"><code class="whitespace-pre!"><span><span>CircuitCrafters/
    CMakeLists.txt
    external/nlohmann_json.hpp
    src/
      main.cpp
      mainwindow.h
      mainwindow.cpp
      core.h
      core.cpp
    levels/level1.json
  </span></span></code></div></div></pre>

- **Generate UI (quick option)**

  - Open Qt Creator, create a new Widget MainWindow with the exact `objectName` values: `graphicsView`, `evaluateButton`, `pbWire`, `pbInput`, `pbAND`, `pbOR`, `pbNOT`, `pbOutput`. Add menu actions for Load/Save if you like.
  - Save the `.ui` so Qt's build generates `ui_mainwindow.h`.

  OR (if you don't want to use Designer), I can give you a tiny hand-coded UI file that creates those widgets programmatically — tell me and I'll produce it.

- **Build**

  <pre class="overflow-visible! px-0!" data-start="17056" data-end="17139"><div class="contain-inline-size rounded-2xl corner-superellipse/1.1 relative bg-token-sidebar-surface-primary"><div class="sticky top-9"><div class="absolute end-0 bottom-0 flex h-9 items-center pe-2"><div class="bg-token-bg-elevated-secondary text-token-text-secondary flex items-center gap-4 rounded-sm px-2 font-sans text-xs"></div></div></div><div class="overflow-y-auto p-4" dir="ltr"><code class="whitespace-pre!"><span><span>mkdir</span><span> build
  </span><span>cd</span><span> build
  cmake ..
  make -j4
  ./circuit_crafters
  </span></span></code></div></div></pre>

  (On Windows use the Visual Studio generator or Qt Creator.)

- **Run**

  - Use File -> Load to open `levels/level1.json`.
  - Use palette buttons to change selected component type.
  - Click on grid cells to place components.
  - Click Evaluate to view outputs for each Output cell.
