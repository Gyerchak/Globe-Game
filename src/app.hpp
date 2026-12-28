#pragma once
#include "render/gpu.hpp"
#include <functional>
#include <string>
namespace globe {
enum class Mode { Title, Campaign, Atlas };
enum class Panel { None, Menu, Help, Ledger, Result };
struct Hotspot {
    Box box;
    std::function<void()> fire;
};
class App {
    SDL_Window* window;
    Game game;
    Geography map;
    Ink ui;
    Gpu gpu;
    Camera cam;
    Mode mode = Mode::Title;
    Panel panel = Panel::None;
    int selected = 0, choice = 0, layer = 0;
    int grid = 0;
    bool routes = true, labels = true, hidden = false;
    float relief = 2.9f;
    float width = 1360, height = 768, scale = 1;
    Uint64 noticeUntil = 0;
    bool pointing = false;
    vec2 mouse{-100, -100};
    std::optional<vec2> wheelAnchor;
    void gridMode();
    std::string notice, hint;
    std::vector<Hotspot> spots;
    std::vector<std::pair<Box, int>> markers;
    bool quiet = false, canResume = false, hasSave = false, diagnostics = false;
    SDL_AudioStream* audio = nullptr;
    SDL_Cursor *pointer{}, *normalCursor{};
    void sound(bool resolve = false);
    void message(std::string s);
    void registerBox(Box, std::function<void()> f = {});
    void panelBox(Box b, bool frame = true);
    bool button(Box b, string_view s, std::function<void()> f, string_view tip = {}, bool accent = false,
                bool enabled = true);
    void title();
    void ports();
    void campaign();
    void toolbar();
    void overlay();
    void start();
    void home();
    void focus(int id, bool move = true);
    void save(bool manual);
    void load(bool manual);
    void order(Order id);
    void advance();
    void atlas();
    void cycle(int dir);
    void world();
    void key(SDL_Keycode k);
    void click(int count);
    void settings(bool write);
    void move(float dt);
    std::string location() const;

  public:
    bool quit = false;
    int cap = 0;
    float fps = 0;
    App(SDL_Window*, bool debug, bool test);
    ~App();
    void event(const SDL_Event&);
    void frame(float dt, const std::string& shot = {});
    void sample(string_view view);
    void benchmark(int frames);
    int idleTimeout() const;
    void smoke();
};
} // namespace globe
