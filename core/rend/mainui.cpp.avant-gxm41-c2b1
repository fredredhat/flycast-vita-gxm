/*
	Copyright 2020 flyinghead

	This file is part of Flycast.

    Flycast is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 2 of the License, or
    (at your option) any later version.

    Flycast is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with Flycast.  If not, see <https://www.gnu.org/licenses/>.
*/
#include <chrono>
#include <thread>
#include "mainui.h"
#include "hw/pvr/Renderer_if.h"
#include "gui.h"
#include "oslib/oslib.h"
#include "wsi/context.h"
#include "cfg/option.h"
#include "emulator.h"
#include "imgui_driver.h"

#ifdef __vita__
#include <cstdio>
static void vita_mainui_mark(const char *msg)
{
    FILE *f = std::fopen("ux0:data/flycast-v11-mainui.log", "a");
    if (f != nullptr)
    {
        std::fputs(msg, f);
        std::fputc(10, f);
        std::fclose(f);
    }
}
#define VITA_MAINUI_MARK(msg) vita_mainui_mark(msg)
#else
#define VITA_MAINUI_MARK(msg) ((void)0)
#endif


static bool mainui_enabled;
u32 MainFrameCount;
static bool forceReinit;

void UpdateInputState();

bool mainui_rend_frame()
{
	static bool traceFirstFrame = true;
	if (traceFirstFrame)
		VITA_MAINUI_MARK("M07 before os_DoEvents");
	os_DoEvents();
	if (traceFirstFrame)
		VITA_MAINUI_MARK("M08 after os_DoEvents");
	UpdateInputState();
	if (traceFirstFrame)
		VITA_MAINUI_MARK("M09 after UpdateInputState");

	if (gui_is_open() || gui_state == GuiState::VJoyEdit)
	{
		if (traceFirstFrame)
			VITA_MAINUI_MARK("M10 before gui_display_ui");
		gui_display_ui();
		if (traceFirstFrame)
			VITA_MAINUI_MARK("M11 after gui_display_ui");
		// TODO refactor android vjoy out of renderer
		if (gui_state == GuiState::VJoyEdit && renderer != NULL)
			renderer->DrawOSD(true);
#ifndef TARGET_IPHONE
		std::this_thread::sleep_for(std::chrono::milliseconds(16));
#endif
	}
	else
	{
		static bool firstGameRender = true;
		if (firstGameRender)
			VITA_MAINUI_MARK("E01 before emu.render");

		try {
			bool result = emu.render();

			if (firstGameRender) {
				VITA_MAINUI_MARK(result
					? "E02 emu.render returned true"
					: "E02 emu.render returned false");
				firstGameRender = false;
			}

			if (!result)
				return false;
		} catch (const FlycastException& e) {
			if (firstGameRender) {
				VITA_MAINUI_MARK("E03 emu.render exception");
				firstGameRender = false;
			}
			emu.unloadGame();
			gui_stop_game(e.what());
			return false;
		}
	}
	MainFrameCount++;
	traceFirstFrame = false;

	return true;
}

void mainui_init()
{
	VITA_MAINUI_MARK("M02 before rend_init_renderer");
	rend_init_renderer();
	VITA_MAINUI_MARK("M03 after rend_init_renderer");
	rend_resize_renderer();
	VITA_MAINUI_MARK("M04 after rend_resize_renderer");
}

void mainui_term()
{
	rend_term_renderer();
}

void mainui_loop()
{
	mainui_enabled = true;
	VITA_MAINUI_MARK("M01 entering mainui_loop");
	mainui_init();
	VITA_MAINUI_MARK("M05 after mainui_init");
	RenderType currentRenderer = config::RendererType;
	bool traceFirstFrame = true;

	while (mainui_enabled)
	{
		if (traceFirstFrame)
			VITA_MAINUI_MARK("M06 before mainui_rend_frame");
		mainui_rend_frame();
		if (traceFirstFrame)
			VITA_MAINUI_MARK("M12 after mainui_rend_frame");
		if (traceFirstFrame)
			VITA_MAINUI_MARK("M13 before imguiDriver present");
		imguiDriver->present();
		if (traceFirstFrame)
		{
			VITA_MAINUI_MARK("M14 after imguiDriver present");
			traceFirstFrame = false;
		}

		if (config::RendererType != currentRenderer || forceReinit)
		{
			mainui_term();
			int prevApi = isOpenGL(currentRenderer) ? 0 : isVulkan(currentRenderer) ? 1 : currentRenderer == RenderType::DirectX9 ? 2 : 3;
			int newApi = isOpenGL(config::RendererType) ? 0 : isVulkan(config::RendererType) ? 1 : config::RendererType == RenderType::DirectX9 ? 2 : 3;
			if (newApi != prevApi || forceReinit)
				switchRenderApi();
			mainui_init();
			forceReinit = false;
			currentRenderer = config::RendererType;
		}
	}

	mainui_term();
}

void mainui_stop()
{
	mainui_enabled = false;
}

void mainui_reinit()
{
	forceReinit = true;
}
