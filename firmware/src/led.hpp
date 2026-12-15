#pragma once

#include <Arduino.h>
#include <FastLED.h>
#include <atomic>

constexpr int WS_LED_PIN = 16;
constexpr int NUM_LEDS = 80;
constexpr int MAX_BRIGHTNESS = 128;


class Led {
public:
	enum Mode : uint8_t { OFF, SOLID, BREATHE, BLINK, CHASE };

	void set(uint8_t mode, uint8_t red, uint8_t green, uint8_t blue) {
		if (mode > CHASE) return;
		settings_.store((uint32_t(mode) << 24) | (uint32_t(red) << 16) |
		                (uint32_t(green) << 8) | blue);
	}

	bool initLEDs() {
		LED_INIT_OK_ = false;

    		FastLED.addLeds<WS2812, WS_LED_PIN, GRB>(leds_, NUM_LEDS); 
    		FastLED.setBrightness(0);
		
		fill_solid(leds_, NUM_LEDS, CRGB::Black);
		FastLED.show();

		LED_INIT_OK_ = true;
		return LED_INIT_OK_;
	}

	void updateLEDs() {
		uint32_t current = 0, frame = 0;
		CRGB color = CRGB::Black;
		int brightness = 0;
		int dir = 1;

		while (true) {
			const auto settings = settings_.load();
			const auto mode = settings >> 24;
			const bool changed = settings != current;
			if (changed) {
				current = settings;
				frame = 0;
				color = CRGB(uint8_t(settings >> 16), uint8_t(settings >> 8), uint8_t(settings));
				fill_solid(leds_, NUM_LEDS, color);
				brightness = mode == SOLID ? MAX_BRIGHTNESS : 0;
				dir = 1;
			}

			bool show = changed || mode == BREATHE;
			if (mode == BLINK && frame % 20 == 0) {
				brightness = (frame / 20) % 2 == 0 ? MAX_BRIGHTNESS : 0;
				show = true;
			} else if (mode == CHASE && frame % 4 == 0) {
				fill_solid(leds_, NUM_LEDS, CRGB::Black);
				leds_[(frame / 4) % NUM_LEDS] = color;
				brightness = MAX_BRIGHTNESS;
				show = true;
			}
			if (show) {
				FastLED.setBrightness(brightness);
				FastLED.show();
			}

			if (mode == BREATHE) {
				brightness += dir;
				if (brightness >= MAX_BRIGHTNESS || brightness <= 0)
					dir = -dir;
			}
			++frame;
			vTaskDelay(pdMS_TO_TICKS(15));
		}
	}

	bool isInit() const {
		return LED_INIT_OK_;
	}

	static void task(void* arg) {
		Led* led = static_cast<Led*>(arg);
		led->updateLEDs();
	}

private:
	std::atomic<uint32_t> settings_{0};
	CRGB leds_[NUM_LEDS];

	bool LED_INIT_OK_ = false;
};
