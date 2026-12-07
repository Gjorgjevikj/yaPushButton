/**
  @file yaPushButton.h
  @brief yaPushButton: (Yet Another) Push Button library for Arduino - debouncing, press/release events,
  autorepeat with two speeds or gradual acceleration

  @author Dejan Gjorgjevikj
  @version 1.0.0

Header only, polling based (call the functions from loop()), works on any architecture.
Supports active low (default) and active high buttons.

Quick reference (see examples/SimplePushButtonDemo and examples/AutoRepeatButtonDemo):
\code
    #include <yaPushButton.h>

    PushButton<> button(2);                             // active low button on pin 2, 50 ms debounce
    PushButtonAutoRepeat<> plus(3, onPlus);             // calls onPlus() on press and while held

    setup(): button.init(); plus.init();
    loop():  if (button.stateChanged() == BUTTON_PRESSED) { ... }
             plus.handle();
\endcode

History:
- 2018 - v0.9 initial version (c) Dejan Gjorgjevikj
- 09.11.2023 - added "this->" before some function calls to satisfy modern compilers
- 02.08.2025 - spelling mistakes in the comments corrected
- 07.12.2026 - v1.0.0:
  - fixed: Arduino.h include case (Linux/macOS builds), NULL callback call,
    stateChanged()/heldDown() interfering with each other, duplicate keypress on a glitch while held,
    accelerated repeat ignoring repeatDelayAcc
  - removed assert() (no longer forces assert configuration on sketches), internal
    getSinglePress()/setSinglePress() removed from the public interface, all members initialized
  - version macros, stateChanged() returns ButtonStateChange, isDown() (debounced state),
    consistent parameter names, template parameter ACTIVE_HIGH, internal pull-down for active high
    buttons where available, exact (drift free) autorepeat periods
*/

#ifndef YAPUSHBUTTON_H
#define YAPUSHBUTTON_H

/// Library version (major, minor, patch and as a string)
#define YAPUSHBUTTON_VERSION_MAJOR 1
#define YAPUSHBUTTON_VERSION_MINOR 0
#define YAPUSHBUTTON_VERSION_PATCH 0
#define YAPUSHBUTTON_VERSION "1.0.0"

#include <Arduino.h>

/// The result of PushButton::stateChanged()
enum ButtonStateChange { BUTTON_NOCHANGE, BUTTON_PRESSED, BUTTON_RELEASED };

/// <summary>
/// PushButton Template Class
/// </summary>
/// <remarks>
/// Implements a basic push button functionality with debouncing
/// ACTIVE_HIGH = false (default): active low push button that connects the pin to GND when pressed
/// (the internal pull-up is used)
/// ACTIVE_HIGH = true: active high push button that connects the pin to VCC when pressed
/// (the internal pull-down is used where the board has one, otherwise an external pull-down resistor is needed)
///
/// How debouncing works: when a change of the pin is spotted, the button waits for
/// the debounce delay to pass and then reads the pin once more. Only if the new state
/// is still there, the change is accepted (reported). Bouncing during the delay is ignored.
/// As a consequence:
/// - a press (or release) is reported debounceDelay milliseconds after it happens
/// - a press shorter than debounceDelay is ignored, so a long debounce delay
///   (e.g. 500 ms) can be used to react only to buttons that are still held after that time
/// - a short glitch while the button is held (or released) is ignored
///
/// All functions are meant to be called from loop() (polling) - they are not interrupt safe.
/// </remarks>
/// <typeparam name="ACTIVE_HIGH">false (default): active low button, true: active high button</typeparam>
template < bool ACTIVE_HIGH = false >
class PushButton
{
 protected:
// configuration
	 /// <summary> the pin the button is connected to </summary>
	 byte pin;
	 /// <summary> the time for debouncing (maybe should be static ... if common for all buttons) </summary>
	 unsigned long debounceDelay; 

// operation
/// <summary> the time the last (not yet debounced) change of the pin was spotted </summary>
	 unsigned long stateChangedTimeStamp;
/// <summary> the time the current (debounced) press started </summary>
	 unsigned long pressedTimeStamp;
/// <summary> true while waiting for button to stabilize - waiting for the debounce time to pass </summary>
	 bool debounceWaiting : 1;
/// <summary> the debounced state of the button (true = pressed) </summary>
	 bool previousButtonState : 1 ;
/// <summary> the state last reported by stateChanged() </summary>
	 bool reportedState : 1 ;

/// <summary> !!! used for autorepeat feature in derived class PushButtonAutoRepeat but allocated here as bit field to save memory </summary>
	 bool singlePress : 1 ;

	/// <summary> Reads the pin and updates the debounced state </summary>
	/// <remarks> Shared by stateChanged() and heldDown(), so they can be called in any order
	/// and any number of times without stealing state changes from each other </remarks>
	void update()
	{
		bool currentButtonState = isPressed(); // read the state of the button

		if (debounceWaiting) // are we waiting for the debounce period to pass?
		{
			if (millis() - stateChangedTimeStamp > debounceDelay) // been waiting long enough
			{
				debounceWaiting = false;
				if (previousButtonState != currentButtonState) // the change is confirmed
				{
					previousButtonState = currentButtonState;
					if (currentButtonState) // press confirmed - it started when the change was spotted
						pressedTimeStamp = stateChangedTimeStamp;
				}
			}
		}
		else if (previousButtonState != currentButtonState) // spotted a change, start waiting for it to stabilize
		{
			debounceWaiting = true;
			stateChangedTimeStamp = millis(); // mark the time the state change was spotted
		}
	}

	/// <summary> The button is (debounced) pressed but a possible release is being debounced </summary>
	/// <remarks> Used by the autorepeat classes to pause repeating until it is known if it is a release or a glitch </remarks>
	bool releasePending() const
	{
		return debounceWaiting && previousButtonState;
	}

 public:
	 /// <summary> PushButton constructor </summary>
	 /// <param name="Pin"> The pin the button is connected to </param>
	 /// <param name="DebounceDelay"> The delay in milliseconds for debouncing </param>
	PushButton(byte Pin, unsigned long DebounceDelay = 50) :
		pin(Pin), debounceDelay(DebounceDelay), stateChangedTimeStamp(0), pressedTimeStamp(0),
		debounceWaiting(false), previousButtonState(false), reportedState(false), singlePress(false)
	{ }

	/// <summary> initializes the PushButton object </summary>
	void init()
	{
#ifdef INPUT_PULLDOWN
		pinMode(pin, ACTIVE_HIGH ? INPUT_PULLDOWN : INPUT_PULLUP); // use the internal pull-down where the board has one
#else
		pinMode(pin, ACTIVE_HIGH ? INPUT : INPUT_PULLUP); // active high buttons need an external pull-down resistor
#endif
		debounceWaiting = false; // not in debounce
		previousButtonState = false; // not pressed
		reportedState = false;
	}

	/// <summary> Sets the debouncing delay </summary>
	/// <param name="DebounceDelay"> The delay in milliseconds for debouncing </param>
	void setDebounceDelay(unsigned long DebounceDelay)
	{
		debounceDelay = DebounceDelay;
	}

	/// <summary> Gets the debouncing delay </summary>
	/// <returns> the debouncing delay in milliseconds </returns>
	unsigned long getDebounceDelay() const
	{
		return debounceDelay;
	}

	/// <summary> Is the button pressed in the moment (raw pin state, not debounced) </summary>
	/// <returns> true if the pin reads as pressed right now </returns>
	/// <remarks> Use isDown() for the debounced state </remarks>
	bool isPressed()
	{
		// if ACTIVE_HIGH is false (button active low) being pressed means reading a low signal
		// (this is the raw, not debounced state of the pin)
		return digitalRead(pin) == (ACTIVE_HIGH ? HIGH : LOW); // compare explicitly - on some cores digitalRead() returns an enum (PinStatus)
	}

	/// <summary> Is the button pressed (debounced state) </summary>
	/// <returns> true if the button is pressed - the press has been confirmed after the debounce delay </returns>
	/// <remarks> Does not interfere with stateChanged() or heldDown() </remarks>
	bool isDown()
	{
		update();
		return previousButtonState;
	}

	/// <summary> Detect state change of a button </summary>
	/// <returns> BUTTON_PRESSED, BUTTON_RELEASED or BUTTON_NOCHANGE </returns>
	/// <remarks> returns BUTTON_PRESSED if the button has been pressed, but only after the debounce time has passed 
	/// BUTTON_RELEASED if the button has been released but only after the debounce time has passed 
	/// otherwise returns BUTTON_NOCHANGE.
	/// To be called repeatedly in a loop </remarks>
	ButtonStateChange stateChanged()
	{
		update();
		if (reportedState == previousButtonState) // no (debounced) change since the last report
			return BUTTON_NOCHANGE;
		reportedState = previousButtonState;
		return reportedState ? BUTTON_PRESSED : BUTTON_RELEASED;
	}
};

/// <summary>
/// PushButtonAutoRepeat Template Class 
/// </summary>
/// <remarks>
/// Implements a push button functionality with debouncing and autorepeat features
/// ACTIVE_HIGH = false (default): active low push button (connects the pin to GND when pressed),
/// ACTIVE_HIGH = true: active high push button (see PushButton)
/// adds autorepeat features and callback function to be called automatically when the button is pressed
/// keeps track of the time the button has been held pressed
/// </remarks>
/// <typeparam name="ACTIVE_HIGH">false (default): active low button, true: active high button</typeparam>
template < bool ACTIVE_HIGH = false >
class PushButtonAutoRepeat : public PushButton<ACTIVE_HIGH>
{
protected:
	// protected (not private) so that the classes derived from this one can use them too
	using PushButton<ACTIVE_HIGH>::singlePress;
	using PushButton<ACTIVE_HIGH>::pressedTimeStamp;
	using PushButton<ACTIVE_HIGH>::previousButtonState;

	/// <summary> Calls the registered callback function (if any) </summary>
	void fire()
	{
		if (keyPressCallback)
			keyPressCallback();
	}

	/// <summary> Checks if a repeat period has passed since the last keypress, and if so advances the timing </summary>
	/// <param name="Period"> The repeat period in milliseconds </param>
	/// <returns> true if a new keypress is due </returns>
	/// <remarks> Keeps an exact rate (no drift); if the loop was delayed for longer than a period
	/// it restarts from now (no burst of catch-up keypresses) </remarks>
	bool repeatDue(unsigned long Period)
	{
		unsigned long since = millis() - lastChangeTime;
		if (since < Period)
			return false;
		lastChangeTime = (since >= 2 * Period) ? millis() : lastChangeTime + Period;
		return true;
	}

	/// <summary> the delay before autorepeat begins </summary> 
	unsigned long repeatDelay; 
	/// <summary> the auto repeating period </summary> 
	unsigned long repeatPeriod; 
	/// <summary> the function to be called on each keypress event </summary> 
	void(*keyPressCallback)();

	// operational
	/// <summary> the time the last update was called in autorepeat </summary> 
	unsigned long lastChangeTime; 

public:
	/// <summary> PushButtonAutoRepeat constructor </summary>
	/// <param name="Pin"> The pin the button is connected to </param>
	/// <param name="KeyPressCallbackFunction"> The function to be called on each keypress </param>
	/// <param name="RepeatDelay"> The delay in milliseconds before autorepeat begins </param>
	/// <param name="AutoRepeatingPeriod"> The period in milliseconds at which a new keypress will be automatically produced </param>
	/// <param name="DebounceDelay"> The delay in milliseconds for debouncing </param>
	PushButtonAutoRepeat(byte Pin, void(*KeyPressCallbackFunction)() = NULL, 
		unsigned long RepeatDelay = 500, unsigned long AutoRepeatingPeriod = 200, unsigned long DebounceDelay = 50) :
		PushButton<ACTIVE_HIGH>(Pin, DebounceDelay), repeatDelay(RepeatDelay), repeatPeriod(AutoRepeatingPeriod),
		keyPressCallback(KeyPressCallbackFunction), lastChangeTime(0)
	{ }

	/// <summary> initializes the PushButtonAutoRepeat object </summary>
	void init()
	{
		PushButton<ACTIVE_HIGH>::init();
		singlePress = false;
	}

	/// <summary> Registers the callback function to be called on each keypress </summary>
	/// <param name="KeyPressCallbackFunction"> The function to be called on each keypress </param>
	void registerKeyPressCallback(void(*KeyPressCallbackFunction)())
	{
		keyPressCallback = KeyPressCallbackFunction;
	}

	/// <summary> Sets the delay the button has to be held pressed before autorepeat starts </summary>
	/// <param name="RepeatDelay"> The delay in milliseconds before autorepeat begins </param>
	void setRepeatDelay(unsigned long RepeatDelay)
	{
		repeatDelay = RepeatDelay;
	}

	/// <summary> Gets the delay the button has to be held pressed before autorepeat starts </summary>
	/// <returns> The delay in milliseconds before autorepeat begins </returns>
	unsigned long getRepeatDelay() const
	{
		return repeatDelay;
	}
	
	/// <summary> Sets the period at which a new keypress will be automatically produced</summary>
	/// <param name="AutoRepeatingPeriod"> The period in milliseconds at which a new keypress will be automatically produced </param>
	void setRepeatPeriod(unsigned long AutoRepeatingPeriod)
	{
		repeatPeriod = AutoRepeatingPeriod;
	}

	/// <summary> Gets the period at which a new keypress will be automatically produced</summary>
	/// <returns> The period in milliseconds at which a new keypress is automatically produced </returns>
	unsigned long getRepeatPeriod() const
	{
		return repeatPeriod;
	}

	/// <summary> For how long the button has been held pressed </summary>
	/// <returns> the time in milliseconds the button is being held pressed (measured from the start of the press),
	/// 0 if the button is not (debounced) pressed </returns>
	/// <remarks> Does not interfere with stateChanged() - both can be used on the same button in any order </remarks>
	unsigned long heldDown()
	{
		this->update();
		if (!previousButtonState) // not pressed (debounced)
			return 0UL;
		unsigned long r = millis() - pressedTimeStamp;
		return r ? r : 1UL; // 0 means "not pressed", so never return it while pressed
	}

	/// <summary> To be called repeatedly in a loop (services auto repeating calls) </summary>
	/// <remarks> The callback function should be registered first (otherwise nothing is called)
	/// keeps track of the button state and calls the callback function
	/// one call after the debounce time has passed and then, if the button is still being held down 
	/// for more than repeatDelay ms, autorepeat starts calling the function every repeatPeriod ms </remarks> 
	void handle()
	{
		unsigned long bpDur = heldDown(); // will return value > 0 if the button is pressed
		if (!singlePress && bpDur) // first notice of this keypress
		{
			fire();
			singlePress = true;
			lastChangeTime = millis();
		}
		if (bpDur > repeatDelay && !this->releasePending()) // held pressed for more than repeatDelay ms (pause while a release is being debounced)
		{
			if (repeatDue(repeatPeriod)) // if the period for repeating has passed, fire another press
				fire();
		}
		if (bpDur == 0) // button is released (debounced) - reset the single press flag
			singlePress = false;
	}
};

/// <summary>
/// PushButton2SpeedAutoRepeat Template Class 
/// </summary>
/// <remarks>
/// Implements a push button functionality with debouncing and autorepeat feature with slow and faster speed
/// starts to repeat faster after the button has been held longer
/// ACTIVE_HIGH = false (default): active low push button (connects the pin to GND when pressed),
/// ACTIVE_HIGH = true: active high push button (see PushButton)
/// adds autorepeat features and callback function to be called automatically when the button is pressed
/// keeps track of the time the button has been held pressed
/// </remarks>
/// <typeparam name="ACTIVE_HIGH">false (default): active low button, true: active high button</typeparam>
template < bool ACTIVE_HIGH = false >
class PushButton2SpeedAutoRepeat : public PushButtonAutoRepeat<ACTIVE_HIGH>
{
protected:
	using PushButtonAutoRepeat<ACTIVE_HIGH>::singlePress;
	using PushButtonAutoRepeat<ACTIVE_HIGH>::lastChangeTime;
	using PushButtonAutoRepeat<ACTIVE_HIGH>::repeatDelay;
	using PushButtonAutoRepeat<ACTIVE_HIGH>::repeatPeriod;

	/// <summary> when held down the delay before autorepeat changes to faster speed </summary>
	unsigned long repeatDelayAcc; // if not greater than repeatDelay, autorepeat starts at the faster speed
	/// <summary> the period for faster auto repeating </summary> 
	unsigned long repeatPeriodAcc;

public:
	/// <summary> PushButton2SpeedAutoRepeat constructor </summary>
	/// <param name="Pin"> The pin the button is connected to </param>
	/// <param name="KeyPressCallbackFunction"> The function to be called on each keypress </param>
	/// <param name="RepeatDelay"> The delay in milliseconds before autorepeat begins </param>
	/// <param name="AutoRepeatingPeriod"> The period in milliseconds at which a new keypress will be automatically produced </param>
	/// <param name="RepeatDelayAcc"> The delay before autorepeat starts to accelerate </param>
	/// <param name="RepeatPeriodAcc"> The period in milliseconds for autorepeat at faster speed </param>
	/// <param name="DebounceDelay"> The delay in milliseconds for debouncing </param>
	PushButton2SpeedAutoRepeat(byte Pin, void(*KeyPressCallbackFunction)() = NULL,
		unsigned long RepeatDelay = 500, unsigned long AutoRepeatingPeriod = 200,
		unsigned long RepeatDelayAcc = 2000, unsigned long RepeatPeriodAcc = 50, unsigned long DebounceDelay = 50)
		: PushButtonAutoRepeat<ACTIVE_HIGH>(Pin, KeyPressCallbackFunction, RepeatDelay, AutoRepeatingPeriod, DebounceDelay),
		repeatDelayAcc(RepeatDelayAcc), repeatPeriodAcc(RepeatPeriodAcc) 
	{ 
	}

	/// <summary> Sets the delay before accelerated autorepeat begins </summary>
	/// <param name="RepeatDelayAcc"> The delay in milliseconds before accelerated autorepeat begins
	/// (should be greater than RepeatDelay, otherwise autorepeat starts at the faster speed) </param>
	void setRepeatDelayAcc(unsigned long RepeatDelayAcc)
	{
		repeatDelayAcc = RepeatDelayAcc;
	}

	/// <summary> Gets the delay the button has to be held pressed before accelerated autorepeat begins </summary>
	/// <returns> The delay in milliseconds before accelerated autorepeat begins </returns>
	unsigned long getRepeatDelayAcc() const
	{
		return repeatDelayAcc;
	}

	/// <summary> Sets the period at which a new keypress will be automatically produced in accelerated speed </summary>
	/// <param name="RepeatPeriodAcc"> The period in milliseconds at which a new keypress will be automatically produced in accelerated speed</param>
	void setRepeatPeriodAcc(unsigned long RepeatPeriodAcc)
	{
		repeatPeriodAcc = RepeatPeriodAcc;
	}

	/// <summary> Gets the period at which a new keypress is automatically produced in accelerated speed </summary>
	/// <returns> The period in milliseconds at which a new keypress is automatically produced in accelerated speed </returns>
	unsigned long getRepeatPeriodAcc() const
	{
		return repeatPeriodAcc;
	}

	/// <summary> To be called repeatedly in a loop (services auto repeating calls) </summary>
	/// <remarks> The callback function should be registered first (otherwise nothing is called)
	/// keeps track of the button state and calls the callback function
	/// one call after the debounce time has passed and then, if the button is still being held down 
	/// for more than repeatDelay ms, autorepeat starts calling the function every repeatPeriod ms 
	/// after repeatDelayAcc milliseconds starts to autorepeat at faster speed
	/// (replaces PushButtonAutoRepeat::handle()) </remarks> 
	void handle()
	{
		unsigned long bpDur = this->heldDown();
		if (!singlePress && bpDur) // first notice of this keypress
		{
			this->fire();
			singlePress = true;
			lastChangeTime = millis();
		}
		if (bpDur > repeatDelay && !this->releasePending())
		{
			if (this->repeatDue(bpDur > repeatDelayAcc ? repeatPeriodAcc : repeatPeriod)) // faster after repeatDelayAcc
				this->fire();
		}
		if (bpDur == 0)
			singlePress = false;
	}
};

/// <summary>
/// PushButtonAutoAcceleratedRepeat Template Class 
/// </summary>
/// <remarks>
/// Implements a push button functionality with debouncing and autorepeat feature with acceleration
/// repeats faster as the button is being held longer
/// ACTIVE_HIGH = false (default): active low push button (connects the pin to GND when pressed),
/// ACTIVE_HIGH = true: active high push button (see PushButton)
/// adds autorepeat features and callback function to be called automatically when the button is pressed
/// keeps track of the time the button has been held pressed
/// </remarks>
/// <typeparam name="ACTIVE_HIGH">false (default): active low button, true: active high button</typeparam>
// adds acceleration (faster repeat rate) as the button is being held pressed longer
template < bool ACTIVE_HIGH = false >
class PushButtonAutoAcceleratedRepeat : public PushButtonAutoRepeat<ACTIVE_HIGH>
{
protected:
	using PushButtonAutoRepeat<ACTIVE_HIGH>::singlePress;
	using PushButtonAutoRepeat<ACTIVE_HIGH>::lastChangeTime;
	using PushButtonAutoRepeat<ACTIVE_HIGH>::repeatDelay;
	using PushButtonAutoRepeat<ACTIVE_HIGH>::repeatPeriod;

	/// <summary> when held down the delay before autorepeat starts to accelerate </summary> 
	unsigned long repeatDelayAcc; 
	/// <summary> the acceleration factor </summary> 
	unsigned long repeatAcc; 
	/// <summary> minimum period below which it will not accelerate </summary> 
	unsigned long repeatMinPeriod; 
	/// <summary> the current period for autorepeat </summary> 
	unsigned long currentRepeatPeriod; 

public:
	/// <summary> PushButtonAutoAcceleratedRepeat constructor </summary>
	/// <param name="Pin"> The pin the button is connected to </param>
	/// <param name="KeyPressCallbackFunction"> The function to be called on each keypress </param>
	/// <param name="RepeatDelay"> The delay in milliseconds before autorepeat begins </param>
	/// <param name="AutoRepeatingPeriod"> The period in milliseconds at which a new keypress will be automatically produced </param>
	/// <param name="RepeatDelayAcc"> The delay before autorepeat starts to accelerate </param>
	/// <param name="RepeatAcc"> The acceleration: milliseconds by which the repeat period is shortened on each repeat (after RepeatDelayAcc) </param>
	/// <param name="RepeatMinPeriod"> The period in milliseconds below which it will not accelerate </param>
	/// <param name="DebounceDelay"> The delay in milliseconds for debouncing </param>
	PushButtonAutoAcceleratedRepeat(byte Pin, void(*KeyPressCallbackFunction)() = NULL,
		unsigned long RepeatDelay = 500, unsigned long AutoRepeatingPeriod = 200, 
		unsigned long RepeatDelayAcc = 2000, unsigned long RepeatAcc = 10, 
		unsigned long RepeatMinPeriod = 20, unsigned long DebounceDelay = 50)
		: PushButtonAutoRepeat<ACTIVE_HIGH>(Pin, KeyPressCallbackFunction, RepeatDelay,
			AutoRepeatingPeriod, DebounceDelay), repeatDelayAcc(RepeatDelayAcc), 
			repeatAcc(RepeatAcc), repeatMinPeriod(RepeatMinPeriod), currentRepeatPeriod(AutoRepeatingPeriod)
	{ }

	/// <summary> Sets the delay before accelerated autorepeat begins </summary>
	/// <param name="RepeatDelayAcc"> The delay in milliseconds before accelerated autorepeat begins
	/// (if not greater than RepeatDelay, autorepeat accelerates from the first repeat) </param>
	void setRepeatDelayAcc(unsigned long RepeatDelayAcc)
	{
		repeatDelayAcc = RepeatDelayAcc;
	}

	/// <summary> Gets the delay the button has to be held pressed before accelerated autorepeat begins </summary>
	/// <returns> The delay in milliseconds before accelerated autorepeat begins </returns>
	unsigned long getRepeatDelayAcc() const
	{
		return repeatDelayAcc;
	}

	/// <summary> Sets the acceleration rate </summary>
	/// <param name="RepeatAcc"> The amount in milliseconds by which the repeat period is shortened after each automatically produced keypress </param>
	void setRepeatAcc(unsigned long RepeatAcc)
	{
		repeatAcc = RepeatAcc;
	}

	/// <summary> Gets the acceleration rate </summary>
	/// <returns> The acceleration (in milliseconds decremented in each step) </returns>
	unsigned long getRepeatAcc() const
	{
		return repeatAcc;
	}

	/// <summary> Sets the minimum period at which a new keypress will be automatically produced in accelerated speed (determines maximum speed of autorepeat) </summary>
	/// <param name="RepeatMinPeriod"> The period in milliseconds at which a new keypress will be automatically produced in accelerated speed</param>
	void setRepeatMinPeriod(unsigned long RepeatMinPeriod)
	{
		repeatMinPeriod = RepeatMinPeriod;
	}

	/// <summary> Gets the period at which a new keypress is automatically produced in accelerated speed </summary>
	/// <returns> The period in milliseconds at which a new keypress is automatically produced in accelerated speed </returns>
	unsigned long getRepeatMinPeriod() const
	{
		return repeatMinPeriod;
	}

	/// <summary> To be called repeatedly in a loop (services auto repeating calls) </summary>
	/// <remarks> The callback function should be registered first (otherwise nothing is called)
	/// keeps track of the button state and calls the callback function
	/// one call after the debounce time has passed and then, if the button is still being held down 
	/// for more than repeatDelay ms, autorepeat starts calling the function every repeatPeriod ms 
	/// after repeatDelayAcc milliseconds starts to accelerate autorepeat by repeatAcc down to repeatMinPeriod
	/// (replaces PushButtonAutoRepeat::handle()) </remarks> 
	void handle()
	{
		unsigned long bpDur = this->heldDown();
		if (!singlePress && bpDur) // first notice of this keypress
		{
			this->fire();
			singlePress = true;
			lastChangeTime = millis();
			currentRepeatPeriod = repeatPeriod;
		}
		if (bpDur > repeatDelay && !this->releasePending())
		{
			if (this->repeatDue(currentRepeatPeriod))
			{
				this->fire();
				if (bpDur > repeatDelayAcc) // held long enough - accelerate (shorten the period) down to repeatMinPeriod
				{
					if (currentRepeatPeriod >= repeatMinPeriod + repeatAcc)
						currentRepeatPeriod -= repeatAcc;
					else if (currentRepeatPeriod > repeatMinPeriod)
						currentRepeatPeriod = repeatMinPeriod;
				}
			}
		}
		if (bpDur == 0)
			singlePress = false;
	}
};

#endif // YAPUSHBUTTON_H

