// Tap length comes from the SDL event's own timestamp, not from when the game
// got round to polling.  One slow frame can deliver a press and its release in
// the same poll (or the press a frame late), so poll-time stamps turn a long
// hold into a tap and a quick click into a hold (issue #62).
//
// Events go through the real SDL queue and the real window event pumps, with
// the production tap window.

#include <Poseidon/Foundation/Framework/AppFrame.hpp>
#include <Poseidon/Graphics/Dummy/EngineDummy.hpp>
#include <Poseidon/Input/InputDeviceConstants.hpp>
#include <Poseidon/Input/KeyInput.hpp>
#include <PoseidonGL33/SDLEventWindow.hpp>
#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

using namespace Poseidon;
namespace Poseidon
{
extern Input GInput;
}

namespace
{
constexpr int kRight = 1; // engine index of the right button (SDL_BUTTON_RIGHT is 3)

// The engine clock (GlobalTickCount) under test control: the time of the poll.
class PollClock : public Foundation::AppFrameFunctions
{
  public:
    DWORD TickCount() override { return nowMs; }
    DWORD nowMs = 0;
};

void PushRight(bool down, Uint64 atMs)
{
    SDL_Event ev = {};
    ev.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    ev.button.timestamp = SDL_MS_TO_NS(atMs);
    ev.button.button = SDL_BUTTON_RIGHT;
    ev.button.down = down;
    ev.button.clicks = 1;
    REQUIRE(SDL_PushEvent(&ev));
}

// One frame: pump the SDL queue at engine time pollMs, then process the mouse.
template <class Pump>
void PollFrame(Pump& pump, PollClock& clock, DWORD pollMs)
{
    clock.nowMs = pollMs;
    pump.HandleEvents();
    MouseState::CursorAccum cursor;
    GInput.mouse.Update(cursor, 0, false, Foundation::UITime(1000), nullptr);
}

// Swaps in a fresh MouseState with the default tap window, an empty SDL queue
// and the fake poll clock.
class MouseEventFixture
{
  public:
    MouseEventFixture() : savedMouse(GInput.mouse), savedFrame(Foundation::CurrentAppFrameFunctions)
    {
        REQUIRE(SDL_InitSubSystem(SDL_INIT_EVENTS));
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        GInput.mouse = MouseState();
        Foundation::CurrentAppFrameFunctions = &clock;
        REQUIRE(GInput.mouse.tapWindowMs == kDefaultTapWindowMs);
    }
    ~MouseEventFixture()
    {
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        Foundation::CurrentAppFrameFunctions = savedFrame;
        GInput.mouse = savedMouse;
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
    }

    PollClock clock;

  private:
    MouseState savedMouse;
    Foundation::AppFrameFunctions* savedFrame;
};

template <class Pump>
void CheckTapTiming(Pump& pump, PollClock& clock)
{
    const auto tapped = [] { return GInput.mouse.buttonsTapToDo[kRight]; };

    SECTION("a 100 ms click delivered in one delayed poll is a tap")
    {
        PushRight(true, 5000);
        PushRight(false, 5100);
        PollFrame(pump, clock, 5450);
        CHECK(tapped());
        CHECK_FALSE(GInput.mouse.right);
    }

    SECTION("a 400 ms hold delivered in one delayed poll is not a tap")
    {
        PushRight(true, 5000);
        PushRight(false, 5400);
        PollFrame(pump, clock, 5450);
        CHECK_FALSE(tapped());
        CHECK_FALSE(GInput.mouse.right);
    }

    SECTION("a 100 ms click stays a tap when its release is polled late")
    {
        PushRight(true, 5000);
        PollFrame(pump, clock, 5010);
        CHECK(GInput.mouse.right);
        CHECK_FALSE(tapped());

        PushRight(false, 5100);
        PollFrame(pump, clock, 5400);
        CHECK(tapped());
        CHECK_FALSE(GInput.mouse.right);
    }

    SECTION("a 400 ms hold stays a hold when its press is polled late")
    {
        PushRight(true, 5000);
        PollFrame(pump, clock, 5300);
        CHECK(GInput.mouse.right);
        CHECK_FALSE(tapped());

        PushRight(false, 5400);
        PollFrame(pump, clock, 5410);
        CHECK_FALSE(tapped());
        CHECK_FALSE(GInput.mouse.right);
    }
}
} // namespace

TEST_CASE("Tap timing uses the SDL event time: GL33 window pump", "[input][mouse][tap]")
{
    MouseEventFixture fixture;
    SDLEventWindow window;
    CheckTapTiming(window, fixture.clock);
}

TEST_CASE("Tap timing uses the SDL event time: dummy engine pump", "[input][mouse][tap]")
{
    MouseEventFixture fixture;
    EngineDummy engine;
    CheckTapTiming(engine, fixture.clock);
}
