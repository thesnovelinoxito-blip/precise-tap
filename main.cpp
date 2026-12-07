// Precise Tap: aplica cada clic en el sub-frame donde ocurrió.
// Idea: en vez de aplicar el input al inicio del frame, se guarda con su
// timestamp y se divide la física en tramos: avanzar hasta el instante del
// clic, aplicar el clic, seguir avanzando.

#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <chrono>
#include <deque>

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

	std::deque<PendingInput> g_queue;
	Clock::time_point g_lastFrame{};
	bool g_replaying = false;

	bool isActive(GJBaseGameLayer* layer) {
		return Mod::get()->getSettingValue<bool>("enabled")
			&& typeinfo_cast<PlayLayer*>(layer) != nullptr;
	}
}

class $modify(PreciseTapLayer, GJBaseGameLayer) {
	// Captura el input con su hora en vez de aplicarlo de inmediato.
	void handleButton(bool down, int button, bool isPlayer1) {
		if (g_replaying || !isActive(this)) {
			return GJBaseGameLayer::handleButton(down, button, isPlayer1);
		}
		g_queue.push_back({ Clock::now(), button, down, isPlayer1 });
	}

	void processCommands(float dt) {
		if (!isActive(this)) {
			g_queue.clear();
			g_lastFrame = {};
			return GJBaseGameLayer::processCommands(dt);
		}

		auto now = Clock::now();

		// Duración real del frame anterior; si es rara (pausa, lag), usar dt.
		float frameLen = dt;
		if (g_lastFrame.time_since_epoch().count() != 0) {
			float measured = FSec(now - g_lastFrame).count();
			if (measured > 0.f && measured < 0.1f) frameLen = measured;
		}
		if (frameLen <= 0.f) frameLen = 1.f / 60.f;

		auto frameStart = now - std::chrono::duration_cast<Clock::duration>(FSec(frameLen));

		// En celular los toques llegan agrupados al hilo de render, así que su
		// hora real es anterior. Se corre hacia atrás una fracción del frame.
		float shift = static_cast<float>(
			Mod::get()->getSettingValue<double>("mobile-compensation")
		) * frameLen;
		int maxSteps = static_cast<int>(
			Mod::get()->getSettingValue<int64_t>("max-substeps")
		);

		float done = 0.f;
		int steps = 0;

		while (!g_queue.empty()) {
			auto input = g_queue.front();
			g_queue.pop_front();

			float offset = FSec(input.time - frameStart).count() - shift;
			float frac = std::clamp(offset / frameLen, 0.f, 1.f);
			float target = frac * dt;

			// Avanzar la física hasta el instante del clic.
			if (steps < maxSteps && target - done > 1e-5f) {
				GJBaseGameLayer::processCommands(target - done);
				done = target;
				steps++;
			}

			g_replaying = true;
			GJBaseGameLayer::handleButton(input.down, input.button, input.isPlayer1);
			g_replaying = false;
		}

		// Resto del frame.
		GJBaseGameLayer::processCommands(std::max(dt - done, 0.f));
		g_lastFrame = now;
	}
};

class $modify(PreciseTapPlayLayer, PlayLayer) {
	void resetLevel() {
		g_queue.clear();
		g_lastFrame = {};
		PlayLayer::resetLevel();
	}

	void onQuit() {
		g_queue.clear();
		g_lastFrame = {};
		PlayLayer::onQuit();
	}
};
