#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "money.hpp"
#include "raylib.h"

namespace render {

// The 3D world: models, piles and animations. It only shows what happened;
// it never changes money or shares.
class Scene
{
public:
    Scene();    // loads models, so the window must already be open
    ~Scene();   // unloads them
    Scene(const Scene&) = delete;              // a copy would unload twice
    Scene& operator=(const Scene&) = delete;

    // 'total' is the money that changes hands.
    void onBuy(sim::Cents total, sim::Cents cashAfter, std::int64_t sharesAfter, int quantity = 1);
    void onSell(sim::Cents total, sim::Cents gain, sim::Cents cashAfter, std::int64_t sharesAfter,
                int quantity = 1);
    void onDeposit(sim::Cents amount, sim::Cents cashAfter);
    void reset();
    void update(float seconds);

    // Call draw3D between BeginMode3D and EndMode3D, and drawLabels after it.
    void draw3D(sim::Cents cash, std::int64_t shares) const;
    void drawLabels(const Camera3D& camera, sim::Cents price, sim::Cents lastChange,
                    sim::Cents cash, std::int64_t shares) const;

private:
    enum class Item { Coin, Crate };

    struct Flight
    {
        Item item;
        Vector3 from;
        Vector3 to;
        float delay;      // seconds before it takes off
        float duration;
        float age = 0.0f;
        bool toYou = false;     // not in your pile until it lands
        bool sparkle = false;   // part of a sale that made a profit
    };

    struct Popup
    {
        std::string text;
        Color color;
        float age = 0.0f;
    };

    int incoming(Item item) const;
    void drawItem(Item item, Vector3 position, float spin) const;

    Shader shader_{};
    Model island_{};
    Model market_{};
    Model coin_{};
    Model crate_{};
    std::vector<Flight> flights_;
    std::vector<Popup> popups_;
};

}  // namespace render
