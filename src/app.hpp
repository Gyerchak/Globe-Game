#pragma once
#include "render/gpu.hpp"
#include "sandbox.hpp"
#include "editor.hpp"
#include "world_tiles.hpp"
#include "net/online.hpp"
#include <functional>
#include <string>
namespace globe {
enum class Mode { Title, Campaign, Atlas, Sandbox };
enum class Panel { None, Menu, Help, Ledger, Result, Online, Create, WorldMenu, Census, Lineage };
struct Hotspot {
    Box box;
    std::function<void()> fire;
};
class App {
    SDL_Window* window;
    net::Path storage, autosave, manualsave, hosted, lastInvitation;
    struct Finger {
        SDL_FingerID id{};
        vec2 at{}, start{};
        bool down = false;
    };
    Finger fingers[2]{};
    bool dragged = false, multiGesture = false;
    void touch(const SDL_TouchFingerEvent& event);
    Game game;
    Geography map;
    Ink ui;
    Gpu gpu;
    WorldTiles tiles;
    Camera cam;
    Mode mode = Mode::Title;
    Panel panel = Panel::None;
    int selected = 0, choice = 0, layer = 0;
    int grid = 0;
    bool routes = true, labels = true, hidden = false;
    float relief = 2.9f;
    float width = 1360, height = 768, scale = 1;
    Uint64 noticeUntil = 0, checkpointAfter = 0;
    vec2 inset{}, canvas{};
    void checkpoint();
    bool pointing = false;
    vec2 mouse{-100, -100};
    std::optional<vec2> wheelAnchor, surveyPin;
    void surveyUI();
    int vectors = 1;
    bool migrations = true;
    void mapArrows();
    void mapMarks();
    void navigator();
    bool supplyLayer = false;
    bool logisticsMap() const {
        return supplyLayer && sim && sim->grand() && desk == 5 && !editor && !borderDraft && grid != 2;
    }
    bool overviewDirty = true;
    std::vector<int> overviewOwners;
    vec2 surveyed() const;
    void focusSurvey(vec2 ll, float distance);
    void gridMode();
    std::string notice, hint;
    std::vector<Hotspot> spots;
    std::array<Box, 5> opaquePanels{};
    int panelCount = 0;
    void occlude(Box box);
    std::vector<std::pair<Box, int>> markers;
    bool quiet = false, canResume = false, hasSave = false, diagnostics = false;
    SDL_AudioStream* audio = nullptr;
    SDL_Cursor *pointer{}, *normalCursor{};
    std::unique_ptr<net::Host> server;
    std::unique_ptr<net::Client> client;
    std::vector<std::string> interfaces;
    size_t selectedInterface = 0;
    std::string invitation, netNotice;
    net::Path lastRoom;
    int onlineRevision = -1;
    bool lastInvite = false, savedLink = false;
    std::unique_ptr<Sandbox> offlineWorld;
    Sandbox* sim = nullptr; // offlineWorld, or the connected client's embedded replica
    int hostYear = 0;
    bool councilRoom() const { return client && client->match && client->match->cooperative(); }
    void councilOrder(int code);
    int newSeed = 417, seaLevel = 126, age = 50, core = 50, radius = 50;
    bool useEarth = true, canRestore = false;
    int openingYear = 1444, desk = 0, countryPage = 0;
    void realmUI();
    void decree(Sandbox::Office, int);
    void crest(vec2 center, float radius, int country);
    void realmBox(Box b);
    void advanceMonth();
    void createWorld(bool resume = false);
    void showSetup();
    std::unique_ptr<Editor> editor;
    struct BoundaryEdit {
        int cell, previous, next;
        bool center;
    };
    std::unique_ptr<Sandbox> borderDraft;
    std::vector<BoundaryEdit> edits;
    size_t cursorEdit = 0;
    int paintOwner = 0, lastPaint = -1, previousLayer = 1;
    bool centerTool = false;
    void openBorders();
    void finishBorders(bool keep);
    void borderUI();
    void paintBorder(vec2 point);
    void reverseBorder(bool redo);
    bool painting = false, brushDirty = false;
    void openEditor();
    void editorUI();
    void paintAt(vec2 pos);
    int cellAt(vec2 ll) const;
    void buildMap();
    void strategyUI();
    void command(Strategy::Command order);
    void inspectWorld();
    void worldDialog();
    void census();
    int kinSelection = 2;
    void lineage();
    void saveWorld(bool silent = false);
    void place(int id);
    void selectCell(vec2 lonlat, bool center);
    void action(Planet::Action);
    void changeSpeed(int delta);
    void onlinePanel();
    void hostRoom(bool resume);
    void joinRoom(std::string url);
    void pasteInvite();
    void copyInvite();
    void leaveRoom();
    void demoRoom(bool play);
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
    App(SDL_Window*, bool debug, bool test, net::Path root = {});
    ~App();
    void event(const SDL_Event&);
    void frame(float dt, const std::string& shot = {});
    void sample(string_view view);
    void benchmark(int frames);
    int idleTimeout(int sinceFrameMs = 0) const;
    void idleClock(double seconds);
    void smoke();
    net::Path profile = "saves/online";
    void multiplayer();
    void joinFile(const net::Path& path);
    bool network();
    bool online() const { return bool(client); }
    bool streaming() const { return (!sim || (sim->earth && !editor)) && gpu.streaming(); }
};
} // namespace globe
