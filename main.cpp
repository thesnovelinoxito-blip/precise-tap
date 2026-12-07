// Precise Tap: aplica cada clic en el momento donde ocurrio.
//
// En GD 2.2 la fisica corre en pasos pequenos (processCommands se llama una
// vez por paso, con isLastTick marcando el ultimo del frame). Cada clic se
// guarda con su hora y se aplica en el paso que le corresponde dentro del frame.
//
// Ajuste "Precision de input (Hz)": si es mayor que la frecuencia de pasos del
// juego, cada paso se parte en sub-pasos mas cortos y los clics se aplican
// entre ellos. EXPERIMENTAL: el juego no esta pensado para esto.

#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/GeodeUI.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <string>

using namespace geode::prelude;
using Clock = std::chrono::steady_clock;
using FSec = std::chrono::duration<float>;

namespace {
	struct PendingInput {
		Clock::time_point time;
		int button;
		bool down;
		bool isPlayer1;
	};

	constexpr int kMaxSubSteps = 8;

	std::deque<PendingInput> g_queue;
	Clock::time_point g_prevFrame{};
	Clock::time_point g_curFrame{};
	int g_step = 0;
	bool g_replaying = false;
	bool g_inStep = false;

	bool isActive(GJBaseGameLayer* layer) {
		return Mod::get()->getSettingValue<bool>("enabled")
			&& typeinfo_cast<PlayLayer*>(layer) != nullptr;
	}

	int targetHz() {
		try {
			int hz = std::stoi(Mod::get()->getSettingValue<std::string>("target-hz"));
			return std::clamp(hz, 1, 5000);
		} catch (...) {
			return 240;
		}
	}

	void resetState() {
		g_queue.clear();
		g_prevFrame = {};
		g_curFrame = {};
		g_step = 0;
	}
}

class $modify(PreciseTapLayer, GJBaseGameLayer) {
	// Captura el input con su hora. Si el juego lo llama desde dentro de un
	// paso de fisica, se aplica tal cual (no hay hora util que rescatar).
	void handleButton(bool down, int button, bool isPlayer1) {
		if (g_replaying || g_inStep || !isActive(this)) {
			return GJBaseGameLayer::handleButton(down, button, isPlayer1);
		}
		g_queue.push_back({ Clock::now(), button, down, isPlayer1 });
	}

	void processCommands(float dt, bool isHalfTick, bool isLastTick) {
		if (!isActive(this)) {
			resetState();
			return GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
		}

		// Primer paso del frame: marcar el inicio de este frame.
		if (g_step == 0) {
			g_prevFrame = g_curFrame;
			g_curFrame = Clock::now();
		}

		bool valid = g_prevFrame.time_since_epoch().count() != 0 && dt > 0.f;
		float frameLen = valid ? FSec(g_curFrame - g_prevFrame).count() : 0.f;
		if (frameLen <= 0.f || frameLen > 0.1f) valid = false;

		// Cuantos pasos tiene este frame y cuanto dura cada uno (hora real).
		float stepLen = 0.f;
		float shift = 0.f;
		int subSteps = 1;
		if (valid) {
			int steps = std::max(1, static_cast<int>(std::lround(frameLen / dt)));
			stepLen = frameLen / static_cast<float>(steps);
			// Compensacion movil: los toques llegan con retraso, se corren hacia atras.
			shift = static_cast<float>(
				Mod::get()->getSettingValue<double>("mobile-compensation")
			) * frameLen;
			// Sub-pasos para llegar a la frecuencia pedida.
			subSteps = std::clamp(
				static_cast<int>(std::lround(static_cast<float>(targetHz()) * dt)),
				1, kMaxSubSteps
			);
		}

		// Aplica los clics cuya hora ya paso (o todos, si flushAll).
		auto drain = [&](float limit, bool flushAll) {
			while (!g_queue.empty()) {
				auto const& in = g_queue.front();
				float offset = valid
					? FSec(in.time - g_prevFrame).count() - shift
					: 0.f;

				if (valid && !flushAll && offset >= limit) break;

				auto input = in;
				g_queue.pop_front();

				g_replaying = true;
				GJBaseGameLayer::handleButton(input.down, input.button, input.isPlayer1);
				g_replaying = false;
			}
		};

		for (int j = 0; j < subSteps; ++j) {
			bool lastSub = (j == subSteps - 1);
			bool lastTick = isLastTick && lastSub;

			// Fin de este sub-paso dentro de la ventana del frame.
			float limit = (static_cast<float>(g_step)
				+ static_cast<float>(j + 1) / static_cast<float>(subSteps)) * stepLen;
			drain(limit, lastTick);

			g_inStep = true;
			GJBaseGameLayer::processCommands(
				dt / static_cast<float>(subSteps), isHalfTick, lastTick
			);
			g_inStep = false;
		}

		g_step = isLastTick ? 0 : g_step + 1;
	}
};

// Boton en el menu de pausa que abre los ajustes del mod.
class $modify(PreciseTapPause, PauseLayer) {
	void customSetup() {
		PauseLayer::customSetup();

		auto winSize = CCDirector::sharedDirector()->getWinSize();

		auto sprite = ButtonSprite::create("Precise Tap");
		sprite->setScale(0.7f);

		auto button = CCMenuItemSpriteExtra::create(
			sprite, this, menu_selector(PreciseTapPause::onPreciseTap)
		);

		auto menu = CCMenu::create();
		menu->setID("precise-tap-menu"_spr);
		menu->addChild(button);
		menu->setPosition({ winSize.width / 2.f, 28.f });
		this->addChild(menu, 10);
	}

	void onPreciseTap(CCObject*) {
		openSettingsPopup(Mod::get());
	}
};

class $modify(PreciseTapPlayLayer, PlayLayer) {
	void resetLevel() {
		resetState();
		PlayLayer::resetLevel();
	}

	void onQuit() {
		resetState();
		PlayLayer::onQuit();
	}
};
