#include "core.h"
#include <queue>
#include <set>
#include <sstream>
#include <iostream>
#include "../external/nlohmann_json.hpp"
using json = nlohmann::json;

using namespace std;

static bool jsonToBool(const json& v, bool defaultValue) {
    // Helper: accept lots of JSON formats (true/false, 0/1, "on"/"off", etc.)
    try {
        if (v.is_boolean()) return v.get<bool>();
        if (v.is_number_integer()) return v.get<int>() != 0;
        if (v.is_number_unsigned()) return v.get<unsigned>() != 0;
        if (v.is_number_float()) return v.get<double>() != 0.0;
        if (v.is_string()) {
            const auto s = v.get<string>();
            if (s == "1" || s == "true" || s == "True" || s == "TRUE" || s == "on" || s == "ON") return true;
            if (s == "0" || s == "false" || s == "False" || s == "FALSE" || s == "off" || s == "OFF") return false;
        }
    } catch (...) {
    }
    return defaultValue;
}

Board::Board(int rows, int cols) : R(rows), C(cols), grid(rows*cols) {}
int Board::rows() const { return R; }
int Board::cols() const { return C; }
const Comp& Board::at(int r, int c) const { return grid[r*C + c]; }
Comp& Board::at(int r, int c) { return grid[r*C + c]; }
void Board::clear() { fill(grid.begin(), grid.end(), Comp()); }

vector<Pos> Board::outputsPositions() const {
    vector<Pos> out;
    for(int r=0;r<R;++r) for(int c=0;c<C;++c) {
        if (at(r,c).type == CompType::Output) out.push_back(Pos{r,c});
    }
    return out;
}

bool Board::loadFromJsonString(const string& s) {
    try {
        // Parse the level JSON and rebuild the board size/grid.
        auto j = json::parse(s);
        int rr = j.value("rows", R);
        int cc = j.value("cols", C);
        *this = Board(rr, cc);
        if (j.contains("components")) {
            for (auto &comp : j["components"]) {
                int r = comp["r"]; int c = comp["c"];
                string t = comp["type"];
                CompType ct = CompType::Empty;
                if (t=="Input") { ct=CompType::Input; }
                else if (t=="Wire") ct=CompType::Wire;
                else if (t=="AND") ct=CompType::AND;
                else if (t=="OR") ct=CompType::OR;
                else if (t=="NOT") ct=CompType::NOT;
                else if (t=="XOR") ct=CompType::XOR;
                else if (t=="Output") ct=CompType::Output;
                else if (t=="Resistor") ct=CompType::Resistor;
                else if (t=="Capacitor") ct=CompType::Capacitor;
                else if (t=="Transistor") ct=CompType::Transistor;
                at(r,c).type = ct;
                at(r,c).rotation = comp.value("rot",0);
                at(r,c).locked = comp.contains("locked") ? jsonToBool(comp["locked"], false) : false;
                if (ct==CompType::Input) {
                    // Inputs store their value directly in the cell.
                    if (comp.contains("value")) at(r,c).value = jsonToBool(comp["value"], false);
                    else at(r,c).value = false;
                    at(r,c).fixedInput = at(r,c).locked;
                }
                if (ct==CompType::Output) {
                    // Output cells also store what value we *want* to see for a win.
                    if (comp.contains("target")) at(r,c).targetValue = jsonToBool(comp["target"], true);
                    else if (comp.contains("targetValue")) at(r,c).targetValue = jsonToBool(comp["targetValue"], true);
                }
            }
        }
        return true;
    } catch(...) {
        return false;
    }
}

string Board::toJsonString() const {
    json j;
    j["rows"] = R;
    j["cols"] = C;
    j["components"] = json::array();
    for(int r=0;r<R;++r) for(int c=0;c<C;++c){
        const Comp &cp = at(r,c);
        if (cp.type != CompType::Empty) {
            json cc;
            cc["r"]=r; cc["c"]=c;
            switch(cp.type){
                case CompType::Input: cc["type"]="Input"; cc["value"]=cp.value; break;
                case CompType::Wire: cc["type"]="Wire"; break;
                case CompType::AND: cc["type"]="AND"; break;
                case CompType::OR: cc["type"]="OR"; break;
                case CompType::NOT: cc["type"]="NOT"; break;
                case CompType::XOR: cc["type"]="XOR"; break;
                case CompType::Output: cc["type"]="Output"; break;
                case CompType::Resistor: cc["type"]="Resistor"; break;
                case CompType::Capacitor: cc["type"]="Capacitor"; break;
                case CompType::Transistor: cc["type"]="Transistor"; break;
                default: cc["type"]="Empty"; break;
            }
            cc["rot"]=cp.rotation;
            j["components"].push_back(cc);
        }
    }
    return j.dump(2);
}

// Very simple neighbor helpers: up/down/left/right
static vector<pair<int,int>> neighbors(int r,int c,int R,int C) {
    vector<pair<int,int>> n;
    if (r>0) n.push_back({r-1,c});
    if (r+1<R) n.push_back({r+1,c});
    if (c>0) n.push_back({r,c-1});
    if (c+1<C) n.push_back({r,c+1});
    return n;
}

// Primitive interpretation: wires and gates accept inputs from any adjacent cell for simplicity.
EvalResult evaluateBoard(const Board& b) {
    EvalResult res;
    int R=b.rows(), C=b.cols();
    // We'll compute values for all cells iteratively until stable (or we hit a safety limit).
    vector<vector<optional<bool>>> state(R, vector<optional<bool>>(C, nullopt));

    // Step 1) Seed the grid with the input values.
    for(int r=0;r<R;++r) for(int c=0;c<C;++c){
        if (b.at(r,c).type == CompType::Input) state[r][c] = b.at(r,c).value;
    }
    const int MAX_IT=50;
    for(int iter=0; iter<MAX_IT; ++iter){
        bool changed = false;

        // Step 2) Try to compute each cell from its neighbors.
        for(int r=0;r<R;++r) for(int c=0;c<C;++c){
            const Comp &cp = b.at(r,c);
            if (cp.type == CompType::Input) continue; // fixed
            if (cp.type == CompType::Empty) { /* do nothing */ continue; }

            // Collect any known neighbor values (up/down/left/right).
            vector<bool> invals;
            for(auto &nb : neighbors(r,c,R,C)){
                auto v = state[nb.first][nb.second];
                if (v.has_value()) invals.push_back(*v);
            }
            optional<bool> newval;
            if (cp.type == CompType::Wire) {
                // Wires behave like "OR" for propagation in this simple model.
                if (!invals.empty()) {
                    bool anyTrue = false;
                    for (bool x : invals) anyTrue = anyTrue || x;
                    newval = anyTrue;
                }
            } else if (cp.type == CompType::AND) {
                // AND is true only if all seen inputs are true.
                if (!invals.empty()) {
                    bool s = true; for(bool x: invals) s = s && x; newval = s;
                }
            } else if (cp.type == CompType::OR) {
                // OR is true if any seen input is true.
                if (!invals.empty()) {
                    bool s = false; for(bool x: invals) s = s || x; newval = s;
                }
            } else if (cp.type == CompType::NOT) {
                // NOT uses the first available neighbor value.
                if (!invals.empty()) newval = (!invals[0]);
            } else if (cp.type == CompType::XOR) {
                // XOR is parity: true if an odd number of inputs are true.
                if (!invals.empty()) {
                    bool s=false; for(bool x: invals) s ^= x; newval = s;
                }
            } else if (cp.type == CompType::Output) {
                // Output forwards a signal from a neighbor (the UI compares it to targetValue).
                if (!invals.empty()) newval = invals[0];
            }
            if (newval != state[r][c]) { state[r][c] = newval; changed = true; }
        }
        if (!changed) break;
    }

    // Expose computed cell values for UI coloring.
    for (int r=0; r<R; ++r) {
        for (int c=0; c<C; ++c) {
            if (state[r][c].has_value()) {
                res.cellValues[{r,c}] = *state[r][c];
            }
        }
    }

    // collect outputs
    auto outs = b.outputsPositions();
    for(auto &p : outs) {
        auto v = state[p.r][p.c];
        res.outputs[{p.r,p.c}] = v.value_or(false);
    }
    res.success = true;
    res.message = "Evaluated";
    return res;
}
