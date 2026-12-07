// Precise Tap: aplica cada clic en el paso de física donde ocurrió.
//
// En GD 2.2 la física corre en pasos pequeños (processCommands se llama una
// vez por paso, con isLastTick marcando el último del frame). Antes, todos los
// clics de un frame se aplicaban en el primer paso. Aquí cada clic se guarda
// con su hora y se aplica en el paso que le corresponde dentro del frame.

#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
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
	Clock::time_point g_prevFrame{};
	Clock::time_point g_curFrame{};
	int g_step = 0;
	bool g_replaying = false;
	bool g_inStep = false;

	bool isActive(GJBaseGameLayer* layer) {
		return Mod::get()->getSettingValue<bool>("enabled")
			&& typeinfo_cast<PlayLayer*>(layer) != nullptr;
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
	// paso de física, se aplica tal cual (no hay hora útil que rescatar).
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

		if (!g_queue.empty()) {
			// Hora a la que empieza este paso dentro de la ventana del frame.
			int steps = 1;
			float stepLen = 0.f;
			float shift = 0.f;
			if (valid) {
				steps = std::max(1, static_cast<int>(std::lround(frameLen / dt)));
				stepLen = frameLen / static_cast<float>(steps);
				// Compensación móvil: los toques llegan con retraso, se corren hacia atrás.
				shift = static_cast<float>(
					Mod::get()->getSettingValue<double>("mobile-compensation")
				) * frameLen;
			}
			float limit = static_cast<float>(g_step + 1) * stepLen;

			while (!g_queue.empty()) {
				auto const& in = g_queue.front();
				float offset = valid
					? FSec(in.time - g_prevFrame).count() - shift
					: 0.f;

				// Aún no le toca: esperar al paso siguiente (salvo último paso o sin datos).
				if (valid && !isLastTick && offset >= limit) break;

				auto input = in;
				g_queue.pop_front();

				g_replaying = true;
				GJBaseGameLayer::handleButton(input.down, input.button, input.isPlayer1);
				g_replaying = false;
			}
		}

		g_inStep = true;
		GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
		g_inStep = false;

		g_step = isLastTick ? 0 : g_step + 1;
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
