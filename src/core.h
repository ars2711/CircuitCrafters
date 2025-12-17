#ifndef CORE_H
#define CORE_H

#include <vector>
#include <string>
#include <optional>
#include <map>

enum class CompType { Empty, Input, Wire, AND, OR, NOT, XOR, Output, Resistor, Capacitor, Transistor };

struct Comp {
    CompType type = CompType::Empty;
    int rotation = 0; // 0..3 for orientation if needed
    bool value = false; // For Inputs; otherwise computed
    bool fixedInput = false; // true if this comp is an Input with fixed value
    bool targetValue = true; // only used if type == Output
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
    


    // load/save JSON
    bool loadFromJsonString(const std::string& s);
    std::string toJsonString() const;

    // helpers
    std::vector<Pos> outputsPositions() const;

private:
    int R, C;
    std::vector<Comp> grid;
};

struct EvalResult {
    std::map<std::pair<int,int>, bool> outputs;
    std::map<std::pair<int,int>, bool> cellValues;
    bool success = false;
    std::string message;
};

// Evaluate board: returns outputs for each Output cell and success flag if all outputs match target presence in board
EvalResult evaluateBoard(const Board& b);

#endif // CORE_H
