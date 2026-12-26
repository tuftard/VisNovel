#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <utility>
#include <SFML/Graphics.hpp>
#include <SFML/Window/Event.hpp>

// ASCII city you can walk around
class AsciiCity
{

public:
    enum class Request
    {
        None,
        Exit,
        Shooter,
        AimGame
    };

    AsciiCity();

    void enter();
    Request handleEvent(const sf::Event &e);
    void update(float dt);
    void draw(sf::RenderWindow &w, const sf::Font &font) const;

    // minigame map from the last NPC
    const std::string &requestedMap() const { return pendingMap; }

private:
    static constexpr int W = 104;
    static constexpr int H = 76;
    static constexpr int N = W * H;
    static constexpr float CW = 11.f; // cell size in pixels (tune to your font)
    static constexpr float CH = 20.f;
    static constexpr float BASE = 15.f; // baseline offset inside a cell
    static constexpr unsigned SIZE = 18;

    // where you spawn
    static constexpr float SPAWN_X = 52.5f;
    static constexpr float SPAWN_Y = 34.5f;
    static constexpr float PLAYER_R = 0.3f; // half-size of the player's hitbox, in tiles

    // room size
    static constexpr int ROOM_X = 40;
    static constexpr int ROOM_Y = 28;
    static constexpr int ROOM_W = 24;
    static constexpr int ROOM_H = 14;

    // indoor 3D settings
    static constexpr int VIEW_COLS = 117;        // 117 * 11px  = whole 1280px screen
    static constexpr int VIEW_ROWS = 36;         // 36  * 20px  = whole 720px screen
    static constexpr float VIEW_FOV = 0.9f;      // camera plane length: bigger = wider view
    static constexpr float TURN_SPEED = 2.4f;    // radians per second
    static constexpr float INDOOR_SPEED = 0.55f; // walking speed multiplier indoors

    static inline const sf::Color NEON[6] = {
        {0, 229, 255}, {255, 45, 149}, {255, 210, 63}, {182, 107, 255}, {57, 255, 136}, {255, 122, 61}};
    struct Npc
    {
        int x, y;
        std::string name;
        sf::Color color;
        std::vector<std::string> lines;
        bool fixed = false;
        float timer = 0.f;
        bool shooter = false;
        bool aimGame = false;
        std::string mapName; // map this NPC's minigame uses ("" = default)
    };

    // building doors
    struct Door
    {
        int x, y;
        std::string name;
        std::uint32_t seed; // makes each interior layout repeatable
    };

    std::vector<char> tile;
    std::vector<sf::Color> col, win;
    std::vector<unsigned char> kind; // 0 ground, 1 wall, 2 window, 3 sign, 4 door
    std::vector<unsigned char> solidMap;
    std::vector<Npc> npcs;

    // insides of buildings
    std::vector<Door> doors;
    bool inside = false;
    std::string placeName = "NEO-KOWLOON // WEB DISTRICT";
    sf::Vector2f savedPos{0.f, 0.f};

    // city saved while inside
    std::vector<char> cTile;
    std::vector<sf::Color> cCol, cWin;
    std::vector<unsigned char> cKind, cSolid;
    std::vector<Npc> cNpcs;

    float px = SPAWN_X, py = SPAWN_Y;
    float ang = -1.5707963f; // view direction indoors (radians, -pi/2 = facing "up")
    float t = 0.f;
    bool talking = false;
    bool onDoor = false; // true while standing on a door tile (fires once per step-on)
    int talkNpc = 0;
    size_t talkIndex = 0;
    std::string toastText;
    float toastT = 0.f;
    std::uint32_t seed = 2077;
    std::string pendingMap;

    // warp between city and building
    static constexpr float WARP_TIME = 1.3f; // total seconds: close, swap, open
    float warp = -1.f;                       // -1 = not warping, else 0..WARP_TIME
    bool warpLeaving = false;                // true = leaving a building
    bool warpSwapped = false;                // the swap already happened
    Door warpDoor{0, 0, "", 0};              // building we are warping into

    float rnd();
    bool solidAt(int x, int y) const;
    bool freeTile(int x, int y) const { return !solidAt(x, y); }
    bool hit(float x, float y) const;
    bool loadInterior(const Door &d);
    bool overlapsPlayer(int tx, int ty) const; // would an NPC on this tile touch the player?
    void clearSpawn();                         // move any NPC off the spawn point
    int nearestNpc(float range) const;

    const Door *doorAt(int x, int y) const;
    void enterBuilding(const Door &d);
    void leaveBuilding();
    void generateInterior(const Door &d);

    // indoor 3D view
    void draw3D(sf::VertexArray &va, const sf::Font &font) const;

    // warp effect
    void startWarp(const Door *d); // d = building to enter, nullptr = leave
    void drawBlackHole(sf::RenderWindow &w, const sf::Font &font) const;

    static void glyph(sf::VertexArray &va, const sf::Font &f, char c,
                      float x, float y, sf::Color color);
    static void label(sf::RenderWindow &w, const sf::Font &f, const std::string &s,
                      float x, float y, unsigned size, sf::Color c);

    void generate();
};