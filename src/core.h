#ifndef CORE_H
#define CORE_H

#include <vector>
#include <string>
#include <optional>
#include <map>

enum class CompType { Empty, Input, Wire, AND, OR, NOT, XOR, Output, Resistor, Capacitor, Transistor };

struct Comp {
    CompType type = CompType::Empty;
    int rotation = 0; // 0..3 (kept for future orientation support)
    bool value = false; // used for Inputs; other cells get their value during evaluation
    bool fixedInput = false; // true if this input is locked by the level
    bool targetValue = true; // only used for Output: what value we want to see
    bool locked = false;

    Comp() = default;
    Comp(CompType t) : type(t) {}

    // id or extra fields can be added
};

struct Pos { int r, c; };

class Board {
public:
    Board(int rows = 6, int cols = 6);
    int rows() const;
    int cols() const;
    const Comp& at(int r, int c) const;
    Comp& at(int r, int c);
    void clear();

    bool inBounds(int r, int c) const {
        return r >= 0 && r < rows() && c >= 0 && c < cols();
    }
    


    // Loads a level/save from a JSON string
    bool loadFromJsonString(const std::string& s);

    // Saves the current board to JSON (mainly used for editor/save feature)
    std::string toJsonString() const;

    // helpers
    std::vector<Pos> outputsPositions() const;

private:
    int R, C;
    std::vector<Comp> grid;
};

struct EvalResult {
    // Final value at each Output cell
    std::map<std::pair<int,int>, bool> outputs;

    // Value of each cell that ended up with a computed value (for UI coloring)
    std::map<std::pair<int,int>, bool> cellValues;

    // Note: the UI currently checks targets itself, so success just means "evaluation ran"
    bool success = false;
    std::string message;
};

// Evaluates the board and returns computed values.
// Important: the win check (comparing to targetValue) is done in MainWindow.
EvalResult evaluateBoard(const Board& b);

#endif // CORE_H
