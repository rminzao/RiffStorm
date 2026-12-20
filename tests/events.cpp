#include "../src/input/lane_events.h"

int main() {
    input::LaneEvents queue;
    rhythm::Session game;
    game.reset({{1000, 0, 0}, {1090, 0, 0}, {1090, 1, 0}}, 4);
    SDL_Event e{};
    e.type = SDL_CONTROLLERAXISMOTION;
    e.caxis.which = 8;
    e.caxis.axis = SDL_CONTROLLER_AXIS_TRIGGERLEFT;
    e.caxis.value = 7401;
    e.common.timestamp = 1000;
    queue.push(e, 7);
    queue.push(e, 8);
    e.common.timestamp = 1002;
    e.caxis.value = 7400;
    queue.push(e, 8);
    e = {};
    e.type = SDL_KEYDOWN;
    e.key.keysym.scancode = SDL_SCANCODE_A;
    e.common.timestamp = 1090;
    queue.push(e, 8);
    e.key.repeat = 1;
    queue.push(e, 8);
    e = {};
    e.type = SDL_CONTROLLERBUTTONDOWN;
    e.cbutton.which = 8;
    e.cbutton.button = SDL_CONTROLLER_BUTTON_LEFTSHOULDER;
    e.common.timestamp = 1091;
    queue.push(e, 8);
    if (queue.pending.size() != 4)
        return 1;
    queue.advance(game, 1200, 1200, {true}, {false, true});
    if (game.perfect != 3 || game.mistakes != 0 || !queue.pending.empty())
        return 2;
    if (input::age(4U, 0xfffffffeU) != 6 || input::age(2, 3) != 0)
        return 3;
    e = {};
    e.type = SDL_KEYDOWN;
    e.key.keysym.scancode = SDL_SCANCODE_S;
    queue.push(e, 8);
    e.type = SDL_KEYUP;
    queue.push(e, 8);
    if (!queue.pending.empty())
        return 4;
    // At 25% preview speed, 400 milliseconds of wall time are 100 ms of song.
    input::LaneEvents slow;
    game.reset({{1000, 1, 0}}, 4);
    e.type = SDL_KEYDOWN;
    e.common.timestamp = 600;
    slow.push(e, 8);
    slow.advance(game, 1100, 1000, {false, true}, {}, 25);
    return game.perfect == 1 ? 0 : 5;
}
