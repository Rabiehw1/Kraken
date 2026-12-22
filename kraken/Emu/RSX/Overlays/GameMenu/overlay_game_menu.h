// Modified by Kraken contributors on 2026-12-20 for Arcadia.
// Kraken contributors, 2026. GPL-2.0-only, like the rest of Kraken (LICENSE).
#pragma once

#include "Emu/RSX/Overlays/overlays.h"
#include "Emu/Cell/ErrorCodes.h"

#include <memory>
#include <mutex>
#include <string>
#include <vector>

// Arcadia's game menu (Arcadia's docs/game-menu-and-settings.md): five actions over the paused game. Guide (the PS button)
// or Escape opens it; B, Guide or Escape closes it.

// Set by Kraken's command line handling when Arcadia started the game (caption and footer).
extern bool g_kraken_started_by_arcadia;

namespace rsx
{
	namespace overlays
	{
		struct home_menu_settings;

		struct game_menu_dialog final : public user_interface
		{
		public:
			game_menu_dialog();
			~game_menu_dialog() override;

			void set_render_viewport(u16 width, u16 height) override;
			void update(u64 timestamp_us) override;
			void on_button_pressed(pad_button button_press, bool is_auto_repeat) override;
			compiled_resource get_compiled() override;

			error_code show(std::function<void(s32 status)> on_close);

			// Escape pressed in the game window while the menu is open.
			static atomic_t<bool> s_close_requested;

			enum class tile : u8
			{
				resume,
				save_state,
				load_state,
				controllers,
				settings,
				change_disc,
				screenshot,
				restart,
				manage_saves,
				footer,
				count
			};

		private:
			enum class view : u8
			{
				tiles,
				panel,
				load_state,
				manage_saves,
				settings,
			};

			enum class after_close : u8
			{
				resume,
				save_state,
				load_state,
				screenshot,
				restart,
				quit,
			};

			struct row
			{
				std::string label;
				std::string detail;
				std::string path;
				u32 state_index = 0; // 1 = newest save state; 0 for game saves
				bool is_dir = false;
			};

			view m_view = view::tiles;
			tile m_focus = tile::resume;
			bool m_wide = true;
			usz m_tab = 0;
			usz m_selection[5]{};
			bool m_enabled[static_cast<usz>(tile::count)]{};

			std::vector<row> m_rows;
			usz m_row = 0;
			usz m_first_row = 0;
			bool m_armed = false;
			std::string m_notice;

			std::shared_ptr<home_menu_settings> m_settings;

			bool m_dirty = true;
			bool m_closing = false;
			after_close m_after = after_close::resume;
			u32 m_after_state = 0;
			atomic_t<bool> m_fade_out_done = false;
			compiled_resource m_compiled;
			animation_color_interpolate fade_animation{};

			// Input arrives on the overlay input thread; drawing and update() on the RSX thread.
			std::mutex m_mutex;

			void choose(tile t);
			void move(int dy);
			void build_panel(s16 x, s16 y);
			void begin_close(after_close action, u32 state_index = 0);
			void finish_close();
			void open_page(view v);
			void open_settings(u32 index);
			void leave_settings();
			void list_states();
			void list_saves();
			void page_accept();

			void build();
			void build_tiles(compiled_resource& out, s16 x, s16 y, u16 w);
			void build_page(compiled_resource& out, s16 x, s16 y, u16 w);
		};
	}
}
