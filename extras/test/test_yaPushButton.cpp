// Host-side unit tests for yaPushButton (no Arduino board needed).
// Build and run (from the library folder):
//   g++ -std=c++11 -Wall -Wextra -Wshadow -I extras/test/mock -I src extras/test/test_yaPushButton.cpp -o test && ./test
// Each test drives the real library with a simulated millis() and pin level, one call per millisecond.

#include "yaPushButton.h"
#include <stdio.h>
#include <vector>

unsigned long mock_millis = 0;
int mock_pin_level = HIGH;
int mock_pin_mode = -1;

static int failures = 0;
static int checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { checks++; long _a = (long)(a), _b = (long)(b); if (_a != _b) { failures++; \
    printf("FAIL %s:%d: %s == %s (%ld != %ld)\n", __FILE__, __LINE__, #a, #b, _a, _b); } } while (0)

static std::vector<unsigned long> calls; // the times the callback was called
static void callback() { calls.push_back(mock_millis); }

// Logical button state over time; converted to the pin level of an active low button
typedef bool (*Waveform)(unsigned long t);
static void setPressed(bool pressed, bool activeHigh = false) { mock_pin_level = (pressed != activeHigh) ? LOW : HIGH; }

// Runs handle() of an autorepeat button from t0 to t1 (exclusive)
template <class B> static void runHandle(B& b, unsigned long t0, unsigned long t1, Waveform w)
{
    for (unsigned long t = t0; t != t1; t++) { mock_millis = t; setPressed(w(t)); b.handle(); }
}

struct Events { int pressed, released; };
template <class B> static Events runStateChanged(B& b, unsigned long t0, unsigned long t1, Waveform w, bool activeHigh = false)
{
    Events e = { 0, 0 };
    for (unsigned long t = t0; t != t1; t++)
    {
        mock_millis = t; setPressed(w(t), activeHigh);
        ButtonStateChange s = b.stateChanged();
        if (s == BUTTON_PRESSED) e.pressed++;
        if (s == BUTTON_RELEASED) e.released++;
    }
    return e;
}

static std::vector<unsigned long> intervals()
{
    std::vector<unsigned long> r;
    for (size_t i = 1; i < calls.size(); i++) r.push_back(calls[i] - calls[i - 1]);
    return r;
}

static void reset() { calls.clear(); mock_millis = 0; setPressed(false); }

// ---------------------------------------------------------------------------------------------

static bool press100to400(unsigned long t) { return t >= 100 && t < 400; }
static void test_press_release()
{
    reset(); PushButton<> b(2); b.init();
    CHECK_EQ(mock_pin_mode, INPUT_PULLUP);
    Events e = runStateChanged(b, 0, 600, press100to400);
    CHECK_EQ(e.pressed, 1); CHECK_EQ(e.released, 1);
}

static bool bouncy(unsigned long t)
{
    if (t < 100) return false;
    if (t < 110) return ((t / 2) % 2) == 0; // bouncing on press
    if (t < 500) return true;
    if (t < 510) return ((t / 2) % 2) == 1; // bouncing on release
    return false;
}
static void test_bounce_is_filtered()
{
    reset(); PushButton<> b(2); b.init();
    Events e = runStateChanged(b, 0, 1000, bouncy);
    CHECK_EQ(e.pressed, 1); CHECK_EQ(e.released, 1);
}

static bool tap20ms(unsigned long t) { return t >= 100 && t < 120; }
static void test_short_tap_is_ignored()
{
    reset(); PushButton<> b(2, 50); b.init();
    Events e = runStateChanged(b, 0, 500, tap20ms);
    CHECK_EQ(e.pressed, 0); CHECK_EQ(e.released, 0);
}

static void test_active_high()
{
    reset(); PushButton<true> b(2); b.init();
    CHECK(mock_pin_mode != INPUT_PULLUP);
    Events e = runStateChanged(b, 0, 600, press100to400, true);
    CHECK_EQ(e.pressed, 1); CHECK_EQ(e.released, 1);
}

static unsigned long rollStart = 0xFFFFFF00UL;
static bool pressAcrossRollover(unsigned long t) { return (t - rollStart) >= 200 && (t - rollStart) < 1500; }
static void test_millis_rollover()
{
    reset(); PushButton<> b(2); b.init();
    Events e = runStateChanged(b, rollStart, rollStart + 2000, pressAcrossRollover);
    CHECK_EQ(e.pressed, 1); CHECK_EQ(e.released, 1);

    reset(); PushButtonAutoRepeat<> a(2, callback, 500, 200, 50); a.init();
    runHandle(a, rollStart, rollStart + 2000, pressAcrossRollover);
    CHECK_EQ(calls.size(), 1 + 4); // first press + repeats at 500, 700, 900, 1100 ms of holding (1300 ms hold)
}

static void test_isDown_vs_isPressed()
{
    reset(); PushButton<> b(2); b.init();
    int down = 0, rawOnly = 0;
    for (unsigned long t = 0; t < 600; t++)
    {
        mock_millis = t; setPressed(press100to400(t));
        bool raw = b.isPressed(), deb = b.isDown();
        if (deb) down++;
        if (raw && !deb) rawOnly++;
    }
    CHECK_EQ(down, 300);     // same duration, delayed by the debounce time
    CHECK_EQ(rawOnly, 51);   // the debounce time (> 50 ms)
}

static bool hold(unsigned long t) { return t >= 100; }
static void test_autorepeat_timing()
{
    reset(); PushButtonAutoRepeat<> b(2, callback, 500, 200, 50); b.init();
    runHandle(b, 0, 1450, hold);
    // press confirmed at 151, first repeat when held > 500 ms (601), then exactly every 200 ms
    unsigned long expected[] = { 151, 601, 801, 1001, 1201, 1401 };
    CHECK_EQ(calls.size(), 6);
    for (size_t i = 0; i < calls.size() && i < 6; i++) CHECK_EQ(calls[i], expected[i]);
}

static bool glitchWhileHeld(unsigned long t) { return t >= 100 && t < 2900 && t != 1000; }
static void test_glitch_while_held_no_duplicate()
{
    reset(); PushButtonAutoRepeat<> a(2, callback, 100000, 200, 50); a.init();
    runHandle(a, 0, 3000, glitchWhileHeld);
    CHECK_EQ(calls.size(), 1);

    reset(); PushButton2SpeedAutoRepeat<> b(2, callback, 100000, 200, 200000, 50, 50); b.init();
    runHandle(b, 0, 3000, glitchWhileHeld);
    CHECK_EQ(calls.size(), 1);

    reset(); PushButtonAutoAcceleratedRepeat<> c(2, callback, 100000, 200, 200000, 10, 20, 50); c.init();
    runHandle(c, 0, 3000, glitchWhileHeld);
    CHECK_EQ(calls.size(), 1);
}

static bool press100to1500(unsigned long t) { return t >= 100 && t < 1500; }
static void test_no_repeat_after_release()
{
    reset(); PushButtonAutoRepeat<> b(2, callback, 500, 200, 50); b.init();
    runHandle(b, 0, 2000, press100to1500);
    // 151, 601, 801, 1001, 1201, 1401 - and nothing during the release debounce (1500..1551)
    CHECK_EQ(calls.size(), 6);
    CHECK(calls.back() < 1500);
}

static void test_handle_and_stateChanged_any_order()
{
    for (int order = 0; order < 2; order++)
    {
        reset(); PushButtonAutoRepeat<> b(2, callback, 500, 200, 50); b.init();
        Events e = { 0, 0 };
        for (unsigned long t = 0; t < 600; t++)
        {
            mock_millis = t; setPressed(press100to400(t));
            ButtonStateChange s;
            if (order == 0) { b.handle(); s = b.stateChanged(); }
            else { s = b.stateChanged(); b.handle(); }
            if (s == BUTTON_PRESSED) e.pressed++;
            if (s == BUTTON_RELEASED) e.released++;
        }
        CHECK_EQ(e.pressed, 1); CHECK_EQ(e.released, 1); CHECK_EQ(calls.size(), 1);
    }
}

static void test_no_stale_event_after_handle_only()
{
    reset(); PushButtonAutoRepeat<> b(2, callback, 500, 200, 50); b.init();
    runHandle(b, 0, 1000, press100to400);
    Events e = runStateChanged(b, 1000, 1100, press100to400);
    CHECK_EQ(e.pressed, 0); CHECK_EQ(e.released, 0);
}

static void test_heldDown()
{
    reset(); PushButtonAutoRepeat<> b(2); b.init();
    unsigned long maxHeld = 0;
    for (unsigned long t = 0; t < 700; t++)
    {
        mock_millis = t; setPressed(press100to400(t));
        unsigned long h = b.heldDown();
        if (t < 151) CHECK_EQ(h, 0);          // not confirmed yet
        if (h > maxHeld) maxHeld = h;
    }
    CHECK_EQ(maxHeld, 350);                   // measured from the press (100) until the release is confirmed (450)
    CHECK_EQ(b.heldDown(), 0);
}

static void test_null_callback()
{
    reset(); PushButtonAutoRepeat<> a(2); a.init();
    runHandle(a, 0, 1500, hold); // must not crash
    PushButton2SpeedAutoRepeat<> b(2); b.init();
    runHandle(b, 0, 1500, hold);
    PushButtonAutoAcceleratedRepeat<> c(2); c.init();
    runHandle(c, 0, 1500, hold);
    CHECK(true);
}

static void test_two_speed()
{
    reset(); PushButton2SpeedAutoRepeat<> b(2, callback, 500, 200, 1000, 50, 50); b.init();
    runHandle(b, 0, 1460, hold);
    // 200 ms period until held > 1000 ms (1100), then 50 ms
    unsigned long expected[] = { 151, 601, 801, 1001, 1101, 1151, 1201, 1251, 1301, 1351, 1401, 1451 };
    CHECK_EQ(calls.size(), 12);
    for (size_t i = 0; i < calls.size() && i < 12; i++) CHECK_EQ(calls[i], expected[i]);
}

static void test_accelerated()
{
    reset(); PushButtonAutoAcceleratedRepeat<> b(2, callback, 500, 200, 2000, 10, 20, 50); b.init();
    runHandle(b, 0, 6000, hold);
    std::vector<unsigned long> iv = intervals();
    CHECK(iv.size() > 30);
    if (iv.size() > 30)
    {
        CHECK_EQ(iv[0], 450);                                   // first press -> first repeat (500 ms after the press)
        for (size_t i = 1; i <= 8; i++) CHECK_EQ(iv[i], 200);    // normal rate until held > 2000 ms
        CHECK_EQ(iv[9], 190);                                    // then shorter by 10 ms on each repeat
        CHECK_EQ(iv[10], 180);
        CHECK_EQ(iv.back(), 20);                                 // down to exactly RepeatMinPeriod
    }
    // RepeatDelayAcc is honoured: no acceleration within the first 1.6 s if it is set high
    reset(); PushButtonAutoAcceleratedRepeat<> c(2, callback, 500, 200, 100000, 10, 20, 50); c.init();
    runHandle(c, 0, 6000, hold);
    std::vector<unsigned long> iv2 = intervals();
    for (size_t i = 1; i < iv2.size(); i++) CHECK_EQ(iv2[i], 200);
}

static void test_version()
{
    CHECK_EQ(YAPUSHBUTTON_VERSION_MAJOR, 1);
    CHECK(YAPUSHBUTTON_VERSION[0] == '0' + YAPUSHBUTTON_VERSION_MAJOR);
}

// a class derived from a derived class can use the protected state (H1)
template <bool ACTIVE_HIGH = false> class MyButton : public PushButtonAutoAcceleratedRepeat<ACTIVE_HIGH>
{
public:
    MyButton() : PushButtonAutoAcceleratedRepeat<ACTIVE_HIGH>(2) {}
    bool busy() { return this->singlePress || this->previousButtonState; }
};
static void test_derivation()
{
    reset(); MyButton<> b; b.init();
    CHECK(!b.busy());
}

int main()
{
    test_press_release();
    test_bounce_is_filtered();
    test_short_tap_is_ignored();
    test_active_high();
    test_millis_rollover();
    test_isDown_vs_isPressed();
    test_autorepeat_timing();
    test_glitch_while_held_no_duplicate();
    test_no_repeat_after_release();
    test_handle_and_stateChanged_any_order();
    test_no_stale_event_after_handle_only();
    test_heldDown();
    test_null_callback();
    test_two_speed();
    test_accelerated();
    test_version();
    test_derivation();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
