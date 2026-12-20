// Modified by Kraken contributors on 2026-12-20 for Arcadia.
// Kraken contributors, 2026. GPL-2.0-only, like the rest of Kraken (LICENSE).
#include "stdafx.h"
#include "overlay_game_menu.h"
#include "../overlay_manager.h"
#include "../HomeMenu/overlay_home_menu_settings.h"
#include "Emu/System.h"
#include "Emu/system_config.h"
#include "Emu/emu_callbacks.h"
#include "Emu/savestate_utils.hpp"
#include "Emu/VFS.h"
#include "Loader/PSF.h"
#include "Utilities/date_time.h"
#include "Utilities/File.h"

#include <algorithm>
#include <mutex>
#include <unordered_map>

extern atomic_t<bool> g_user_asked_for_screenshot;

bool g_kraken_started_by_arcadia = false;

namespace rsx
{
	namespace overlays
	{
		atomic_t<bool> game_menu_dialog::s_close_requested = false;

		namespace
		{
			// Arcadia's card (docs/game-menu-and-settings.md). Sizes are the guide's pixels at
			// 1080p, scaled to the overlay's 1280 x 720 canvas, so the card grows with the window.
			constexpr const char* font_name = "RobotoCondensed-Regular.ttf";

			constexpr u16 card_w = 480;
			constexpr u16 pad = 16;
			constexpr u16 title_h = 30;
			constexpr u16 caption_h = 16;
			constexpr u16 tile_h = 48;
			constexpr u16 gap = 6;
			constexpr u16 icon_size = 22;
			constexpr u16 page_rows = 5;

			constexpr u16 title_pt = 13;
			constexpr u16 caption_pt = 9;
			constexpr u16 tile_pt = 17;
			constexpr u16 row_pt = 15;
			constexpr u16 detail_pt = 11;

			constexpr u16 header_h = pad + title_h + caption_h + 8;
			constexpr u16 card_h = header_h + 5 * tile_h + 4 * gap + 4 + 1 + 8 + tile_h + pad;

			color4f rgb(int r, int g, int b, f32 a = 1.f)
			{
				return { r / 255.f, g / 255.f, b / 255.f, a };
			}

			const color4f paper = rgb(249, 246, 241);
			const color4f ink = rgb(24, 24, 25);
			const color4f accent = rgb(15, 35, 173);
			const color4f border = rgb(179, 174, 165);
			const color4f white = rgb(255, 255, 255);
			const color4f grey = rgb(102, 102, 102);
			const color4f disabled = rgb(24, 24, 25, 0.35f);

			std::unordered_map<std::string, std::unique_ptr<image_info>> g_icons;
			std::mutex g_icons_mutex;

			const image_info* icon(const std::string& name)
			{
				std::lock_guard lock(g_icons_mutex);
				auto& slot = g_icons[name];
				if (!slot)
				{
					slot = resource_config::load_icon("arcadia/" + name + ".png");
				}
				return slot && slot->get_data() ? slot.get() : nullptr;
			}

			void add_text(compiled_resource& out, s16 x, s16 y, u16 w, u16 h, std::string_view text, u16 pt, const color4f& color, overlay_element::text_align align = overlay_element::left)
			{
				label l;
				l.set_font(pt, font_name);
				l.set_text(text);
				l.back_color.a = 0.f;
				l.fore_color = color;
				l.align_text(align);
				l.set_pos(x, y);
				l.set_size(w, h);

				u16 tw = 0, th = 0;
				l.measure_text(tw, th, true);
				if (th < h)
				{
					l.set_padding(0, 0, (h - th) / 2, 0);
				}

				out.add(l.get_compiled());
			}

			void add_icon(compiled_resource& out, s16 x, s16 y, u16 size, const std::string& name, const color4f& color)
			{
				if (const image_info* info = icon(name))
				{
					image_view view(size, size);
					view.set_pos(x, y);
					view.set_raw_image(info);
					view.back_color.a = 0.f;
					view.fore_color = color;
					out.add(view.get_compiled());
				}
			}

			void add_box(compiled_resource& out, s16 x, s16 y, u16 w, u16 h, const color4f& fill, const color4f& edge, u8 edge_size, u16 radius = 6)
			{
				rounded_rect box(w, h);
				box.set_pos(x, y);
				box.border_radius = radius;
				box.back_color = fill;
				box.border_color = edge;
				box.border_size = edge_size;
				out.add(box.get_compiled());
			}

			struct tile_info
			{
				const char* icon;
				const char* text;
			};

			constexpr tile_info tiles[] =
			{
				{ "circle-play", "Resume game" },
				{ "download", "Save state" },
				{ "clock-rotate-left", "Load state" },
				{ "gamepad", "Controllers" },
				{ "gears", "Settings" },
				{ "compact-disc", "Change disc" },
				{ "camera", "Screenshot" },
				{ "arrows-rotate", "Restart game" },
				{ "floppy-disk", "Manage saves" },
				{ "arrow-left", "Return to library" },
			};

			// Grid position of each tile: row 0 is Resume (full width), rows 1-4 two columns,
			// row 5 the footer (full width).
			constexpr int tile_row(game_menu_dialog::tile t)
			{
				const int i = static_cast<int>(t);
				return i == 0 ? 0 : i == 9 ? 5 : 1 + (i - 1) / 2;
			}

			constexpr int tile_column(game_menu_dialog::tile t)
			{
				const int i = static_cast<int>(t);
				return (i == 0 || i == 9) ? -1 : (i - 1) % 2;
			}

			game_menu_dialog::tile tile_at(int row, int column)
			{
				if (row <= 0)
					return game_menu_dialog::tile::resume;
				if (row >= 5)
					return game_menu_dialog::tile::footer;
				return static_cast<game_menu_dialog::tile>(1 + (row - 1) * 2 + std::clamp(column, 0, 1));
			}

			std::string size_text(u64 bytes)
			{
				if (bytes >= 1024ull * 1024 * 1024)
					return fmt::format("%.1f GB", bytes / (1024. * 1024 * 1024));
				if (bytes >= 1024ull * 1024)
					return fmt::format("%.1f MB", bytes / (1024. * 1024));
				return fmt::format("%u KB", static_cast<u32>((bytes + 1023) / 1024));
			}
		}

		game_menu_dialog::game_menu_dialog()
		{
			m_allow_input_on_pause = true;
			fade_animation.duration_sec = 0.15f;
			return_code = selection_code::canceled;

			const bool has_title = !Emu.GetTitleID().empty();
			for (bool& e : m_enabled)
				e = true;

			// Every tile stays in place; the ones that can't be used are greyed out.
			m_enabled[static_cast<usz>(tile::change_disc)] = false; // PlayStation 3 games never ask for another disc
			m_enabled[static_cast<usz>(tile::load_state)] = boot_current_game_savestate(true, 1);
			m_enabled[static_cast<usz>(tile::manage_saves)] = has_title;
		}

		game_menu_dialog::~game_menu_dialog() = default;

		void game_menu_dialog::move(int dx, int dy)
		{
			int row = tile_row(m_focus);
			int column = tile_column(m_focus);

			if (dx != 0)
			{
				if (column < 0)
					return;
				const tile next = tile_at(row, column + dx);
				if (tile_column(next) != column && m_enabled[static_cast<usz>(next)])
				{
					m_focus = next;
					m_column = tile_column(next);
				}
				return;
			}

			// Up and down skip greyed-out tiles; full-width rows remember the last column.
			for (row += dy; row >= 0 && row <= 5; row += dy)
			{
				tile next = tile_at(row, static_cast<int>(m_column));
				if (!m_enabled[static_cast<usz>(next)] && tile_column(next) >= 0)
				{
					next = tile_at(row, 1 - static_cast<int>(m_column));
				}
				if (m_enabled[static_cast<usz>(next)])
				{
					m_focus = next;
					if (tile_column(next) >= 0)
						m_column = tile_column(next);
					return;
				}
			}
		}

		void game_menu_dialog::update(u64 timestamp_us)
		{
			{
				std::lock_guard lock(m_mutex);

				if (fade_animation.active)
				{
					fade_animation.update(timestamp_us);
				}

				if (m_view == view::settings && m_settings)
				{
					m_settings->update(timestamp_us);
				}
			}

			// Closing waits for the input thread, so it happens without the lock.
			if (m_fade_out_done.exchange(false))
			{
				finish_close();
			}
		}

		void game_menu_dialog::on_button_pressed(pad_button button_press, bool is_auto_repeat)
		{
			std::lock_guard lock(m_mutex);

			if (fade_animation.active || m_closing)
				return;

			// The console may swap Cross and Circle. Arcadia always uses A to accept
			// and B to go back, independently of the game's regional preference.
			if (g_cfg.sys.enter_button_assignment == enter_button_assign::circle)
			{
				if (button_press == pad_button::circle)
					button_press = pad_button::cross;
				else if (button_press == pad_button::cross)
					button_press = pad_button::circle;
			}
			if (button_press == pad_button::ps)
				button_press = pad_button::circle;
			const bool back = button_press == pad_button::circle;

			switch (m_view)
			{
			case view::settings:
			{
				if (m_settings->handle_button_press(button_press, is_auto_repeat, m_auto_repeat_ms_interval) == page_navigation::exit)
				{
					leave_settings();
				}
				break;
			}
			case view::load_state:
			case view::manage_saves:
			{
				if (back)
				{
					play_sound(sound_effect::cancel);
					m_view = view::tiles;
					m_notice.clear();
					m_armed = false;
					break;
				}

				switch (button_press)
				{
				case pad_button::dpad_up:
				case pad_button::ls_up:
					if (m_row > 0)
						m_row--;
					m_armed = false;
					m_notice.clear();
					play_sound(sound_effect::cursor);
					break;
				case pad_button::dpad_down:
				case pad_button::ls_down:
					if (m_row + 1 < m_rows.size())
						m_row++;
					m_armed = false;
					m_notice.clear();
					play_sound(sound_effect::cursor);
					break;
				case pad_button::cross:
					page_accept();
					break;
				default:
					return;
				}

				m_first_row = std::min(m_first_row, m_row);
				if (m_row >= m_first_row + page_rows)
					m_first_row = m_row - page_rows + 1;
				break;
			}
			case view::tiles:
			{
				if (back)
				{
					play_sound(sound_effect::cancel);
					begin_close(after_close::resume);
					return;
				}

				switch (button_press)
				{
				case pad_button::dpad_up:
				case pad_button::ls_up: move(0, -1); break;
				case pad_button::dpad_down:
				case pad_button::ls_down: move(0, 1); break;
				case pad_button::dpad_left:
				case pad_button::ls_left: move(-1, 0); break;
				case pad_button::dpad_right:
				case pad_button::ls_right: move(1, 0); break;
				case pad_button::cross:
					play_sound(sound_effect::accept);
					choose(m_focus);
					m_dirty = true;
					return;
				default:
					return;
				}

				if (!is_auto_repeat || m_auto_repeat_ms_interval >= m_auto_repeat_ms_interval_default)
				{
					play_sound(sound_effect::cursor);
				}
				break;
			}
			}

			m_dirty = true;
		}

		void game_menu_dialog::choose(tile t)
		{
			if (!m_enabled[static_cast<usz>(t)])
				return;

			switch (t)
			{
			case tile::resume: begin_close(after_close::resume); break;
			case tile::save_state: begin_close(after_close::save_state); break;
			case tile::load_state: open_page(view::load_state); break;
			case tile::controllers: open_settings(true); break;
			case tile::settings: open_settings(false); break;
			case tile::change_disc: break;
			case tile::screenshot: begin_close(after_close::screenshot); break;
			case tile::restart: begin_close(after_close::restart); break;
			case tile::manage_saves: open_page(view::manage_saves); break;
			case tile::footer: begin_close(after_close::quit); break;
			case tile::count: break;
			}
		}

		void game_menu_dialog::open_page(view v)
		{
			m_view = v;
			m_row = 0;
			m_first_row = 0;
			m_armed = false;
			m_notice.clear();

			if (v == view::load_state)
				list_states();
			else
				list_saves();
		}

		void game_menu_dialog::list_states()
		{
			m_rows.clear();

			// RPCS3 keeps a game's save states by date, newest first (Savestate: Max Files).
			for (u32 i = 1; i <= g_cfg.savestate.max_files.get(); i++)
			{
				const std::string path = get_savestate_file(Emu.GetTitleID(), Emu.GetBoot(), i);
				if (path.empty())
					break;

				fs::stat_t st{};
				if (!fs::get_stat(path, st))
					continue;

				row r;
				r.label = fmt::format("Saved %s", date_time::fmt_time("%Y-%m-%d %H:%M", st.mtime));
				r.detail = i == 1 ? "Newest" : size_text(st.size);
				r.path = path;
				r.state_index = i;
				m_rows.push_back(std::move(r));
			}
		}

		void game_menu_dialog::list_saves()
		{
			m_rows.clear();

			const std::string title_id = Emu.GetTitleID();
			if (title_id.empty())
				return;

			// The game's saved games (folders in savedata that start with its product code)
			const std::string dir = vfs::get("/dev_hdd0/home/" + Emu.GetUsr() + "/savedata/");
			if (!dir.empty())
			{
				std::vector<row> saves;
				for (const auto& entry : fs::dir(dir))
				{
					if (!entry.is_directory || entry.is_symlink || entry.name == "." || entry.name == ".." || !entry.name.starts_with(title_id))
						continue;

					row r;
					r.path = dir + (dir.ends_with('/') ? "" : "/") + entry.name;
					r.is_dir = true;

					const psf::registry sfo = psf::load_object(r.path + "/PARAM.SFO");
					if (psf::get_string(sfo, "SAVEDATA_DIRECTORY") != vfs::unescape(entry.name))
						continue;
					std::string name{psf::get_string(sfo, "SUB_TITLE")};
					if (name.empty())
						name = std::string{psf::get_string(sfo, "TITLE")};
					r.label = name.empty() ? entry.name : name;
					r.detail = fmt::format("Saved game, %s", date_time::fmt_time("%Y-%m-%d %H:%M", entry.mtime));
					saves.push_back(std::move(r));
				}

				std::sort(saves.begin(), saves.end(), [](const row& a, const row& b) { return a.label < b.label; });
				m_rows.insert(m_rows.end(), std::make_move_iterator(saves.begin()), std::make_move_iterator(saves.end()));
			}

			// Then its save states
			for (u32 i = 1; i <= g_cfg.savestate.max_files.get(); i++)
			{
				const std::string path = get_savestate_file(title_id, Emu.GetBoot(), i);
				if (path.empty())
					break;

				fs::stat_t st{};
				if (!fs::get_stat(path, st))
					continue;

				row r;
				r.label = fmt::format("State saved %s", date_time::fmt_time("%Y-%m-%d %H:%M", st.mtime));
				r.detail = size_text(st.size);
				r.path = path;
				r.state_index = i;
				m_rows.push_back(std::move(r));
			}
		}

		void game_menu_dialog::page_accept()
		{
			if (m_row >= m_rows.size())
				return;

			const row& r = m_rows[m_row];

			if (m_view == view::load_state)
			{
				if (get_savestate_file(Emu.GetTitleID(), Emu.GetBoot(), r.state_index) != r.path ||
					!is_savestate_compatible(r.path))
				{
					m_notice = "This state is missing or incompatible. The game is still paused.";
					play_sound(sound_effect::dialog_error);
					return;
				}
				play_sound(sound_effect::accept);
				begin_close(after_close::load_state, r.state_index);
				return;
			}

			// Manage saves: A marks the row, A again deletes it.
			if (!m_armed)
			{
				play_sound(sound_effect::accept);
				m_armed = true;
				return;
			}

			// A save is a flat directory. Never descend into unrelated subdirectories
			// or follow filesystem links when deleting a save from the menu.
			bool ok = false;
			if (!fs::is_symlink(r.path))
			{
				if (!r.is_dir)
				{
					ok = fs::remove_file(r.path);
				}
				else
				{
					const psf::registry sfo = psf::load_object(r.path + "/PARAM.SFO");
					const std::string name = vfs::unescape(r.path.substr(r.path.find_last_of("/\\") + 1));
					if (name.starts_with(Emu.GetTitleID()) && psf::get_string(sfo, "SAVEDATA_DIRECTORY") == name)
					{
						std::vector<std::string> files;
						fs::dir folder(r.path);
						bool flat = !!folder;
						for (const auto& item : folder)
						{
							if (item.name == "." || item.name == "..")
								continue;
							if (item.is_directory || item.is_symlink)
							{
								flat = false;
								break;
							}
							files.push_back(r.path + "/" + item.name);
						}
						ok = flat && !files.empty() && std::all_of(files.begin(), files.end(),
							[](const std::string& file) { return fs::remove_file(file); }) && fs::remove_dir(r.path);
					}
				}
			}
			rsx_log.notice("Game menu: deleted '%s' (%s)", r.path, ok ? "ok" : fmt::format("error: %s", fs::g_tls_error));
			m_notice = ok ? fmt::format("Deleted %s.", r.label) : fmt::format("Couldn't delete %s.", r.label);
			play_sound(ok ? sound_effect::dialog_ok : sound_effect::dialog_error);
			m_armed = false;

			list_saves();
			if (m_row >= m_rows.size())
				m_row = m_rows.empty() ? 0 : m_rows.size() - 1;
			m_first_row = std::min(m_first_row, m_row);

			m_enabled[static_cast<usz>(tile::load_state)] = boot_current_game_savestate(true, 1);
		}

		void game_menu_dialog::open_settings(bool controllers)
		{
			// The same snapshot backs Discard, explicit Save and leaving the menu.
			g_backup_cfg.from_string(g_cfg.to_string());
			m_settings = std::make_shared<home_menu_settings>(20, 85, virtual_width - 2 * 20, 540, false, nullptr);
			if (controllers)
			{
				m_settings->select_tab(2); // Audio, Video, Input...
			}
			m_notice.clear();
			m_view = view::settings;
		}

		void game_menu_dialog::leave_settings()
		{
			// A manual save may have changed the baseline since the menu opened.
			const std::string saved = g_backup_cfg.to_string();
			if (g_cfg.to_string() != saved)
			{
				rsx_log.notice("Game menu: saving the settings changed in the menu");
				g_emu_callbacks.update_emu_settings();
				if (!g_emu_callbacks.save_emu_settings(saved))
				{
					rsx_log.error("Could not update the active settings profile");
					play_sound(sound_effect::dialog_error);
					m_notice = "Settings apply to this session only. The profile could not be updated.";
				}
			}

			play_sound(sound_effect::cancel);
			m_settings.reset();
			m_view = view::tiles;
			m_dirty = true;
		}

		void game_menu_dialog::begin_close(after_close action, u32 state_index)
		{
			m_closing = true;
			m_after = action;
			m_after_state = state_index;
			fade_animation.current = color4f(1.f);
			fade_animation.end = color4f(0.f);
			fade_animation.active = true;
			fade_animation.on_finish = [this] { m_fade_out_done = true; };
		}

		void game_menu_dialog::finish_close()
		{
			const after_close action = m_after;
			const u32 state_index = m_after_state;

			close(true, true);

			Emu.BlockingCallFromMainThread([]()
			{
				Emu.Resume();
			});

			{
				switch (action)
				{
				case after_close::resume:
					break;
				case after_close::screenshot:
					rsx_log.notice("Game menu: screenshot");
					g_user_asked_for_screenshot = true;
					break;
				case after_close::save_state:
					rsx_log.notice("Game menu: save state");
					Emu.CallFromMainThread([]()
					{
						if (!g_cfg.savestate.suspend_emu)
						{
							Emu.after_kill_callback = []() { Emu.Restart(true, false); };

							// Keep the game window open
							Emu.SetContinuousMode(true);
						}
						Emu.Kill(false, true);
					});
					break;
				case after_close::load_state:
					rsx_log.notice("Game menu: load state %u", state_index);
					Emu.CallFromMainThread([state_index]() { boot_current_game_savestate(false, state_index); });
					break;
				case after_close::restart:
					rsx_log.notice("Game menu: restart");
					Emu.CallFromMainThread([]()
					{
						Emu.SetContinuousMode(true);
						Emu.Restart(true);
					});
					break;
				case after_close::quit:
					rsx_log.notice("Game menu: %s", g_kraken_started_by_arcadia ? "return to library" : "quit Kraken");
					Emu.CallFromMainThread([]()
					{
						// Arcadia waits for Kraken to exit; outside Arcadia this closes Kraken too.
						Emu.after_kill_callback = []() { Emu.Quit(true); };
						Emu.GracefulShutdown(false, true);
					});
					break;
				}
			}
		}

		void game_menu_dialog::build_tiles(compiled_resource& out, s16 x, s16 y, u16 w)
		{
			const u16 col_w = (w - gap) / 2;

			for (usz i = 0; i < static_cast<usz>(tile::count); i++)
			{
				const tile t = static_cast<tile>(i);
				const int row = tile_row(t);
				const int column = tile_column(t);
				const bool focused = m_focus == t;
				const bool enabled = m_enabled[i];
				const bool footer = t == tile::footer;

				const s16 ty = static_cast<s16>(y + row * (tile_h + gap) + (footer ? 4 + 1 + 8 - gap : 0));
				const s16 tx = static_cast<s16>(column <= 0 ? x : x + col_w + gap);
				const u16 tw = column < 0 ? w : col_w;

				if (footer)
				{
					// The rule above the footer
					add_box(out, x, static_cast<s16>(ty - 8 - 1), w, 1, border, border, 0, 0);
				}

				if (focused)
					add_box(out, tx, ty, tw, tile_h, accent, accent, 0);
				else if (!footer)
					add_box(out, tx, ty, tw, tile_h, paper, border, 1);

				const color4f text_color = focused ? white : !enabled ? disabled : footer ? accent : ink;
				const std::string text = footer && !g_kraken_started_by_arcadia ? "Quit Kraken" : tiles[i].text;

				add_icon(out, static_cast<s16>(tx + 16), static_cast<s16>(ty + (tile_h - icon_size) / 2), icon_size, tiles[i].icon, text_color);
				add_text(out, static_cast<s16>(tx + 16 + icon_size + 10), ty, static_cast<u16>(tw - (16 + icon_size + 10) - 8), tile_h, text, tile_pt, text_color);
			}
		}

		void game_menu_dialog::build_page(compiled_resource& out, s16 x, s16 y, u16 w)
		{
			if (m_rows.empty())
			{
				add_text(out, x, y, w, tile_h, m_view == view::load_state ? "No saved states for this game yet." : "No saves for this game yet.", row_pt, grey);
			}

			for (usz i = m_first_row; i < m_rows.size() && i < m_first_row + page_rows; i++)
			{
				const row& r = m_rows[i];
				const bool focused = i == m_row;
				const s16 ry = static_cast<s16>(y + (i - m_first_row) * (tile_h + gap));

				if (focused)
					add_box(out, x, ry, w, tile_h, accent, accent, 0);
				else
					add_box(out, x, ry, w, tile_h, paper, border, 1);

				const color4f text_color = focused ? white : ink;
				const color4f detail_color = focused ? white : grey;
				const std::string detail = focused && m_armed ? "Press A again to delete" : r.detail;

				add_text(out, static_cast<s16>(x + 16), ry, static_cast<u16>(w * 6 / 10 - 16), tile_h, r.label, row_pt, text_color);
				add_text(out, static_cast<s16>(x + w * 6 / 10), ry, static_cast<u16>(w * 4 / 10 - 16), tile_h, detail, detail_pt, detail_color, overlay_element::right);
			}

			// Scroll marks and the button hint under the list
			const s16 hint_y = static_cast<s16>(y + page_rows * (tile_h + gap) + 4);
			std::string hint = m_view == view::load_state ? "A  Load      B  Back" : "A  Delete      B  Back";
			if (m_rows.size() > page_rows)
				hint = fmt::format("%u of %u      %s", static_cast<u32>(m_row + 1), static_cast<u32>(m_rows.size()), hint);
			add_text(out, x, hint_y, w, 20, m_notice.empty() ? hint : m_notice, detail_pt, grey);
		}

		void game_menu_dialog::build()
		{
			m_compiled.clear();

			// The paused game stays behind the card, dimmed.
			overlay_element dim(virtual_width, virtual_height);
			dim.back_color = { 0.f, 0.f, 0.f, 90.f / 255.f };
			m_compiled.add(dim.get_compiled());

			const s16 x = static_cast<s16>((virtual_width - card_w) / 2);
			const s16 y = static_cast<s16>((virtual_height - card_h) / 2);
			add_box(m_compiled, x, y, card_w, card_h, paper, border, 1, 10);

			const std::string_view title = m_view == view::load_state ? "Load state" : m_view == view::manage_saves ? "Manage saves" : "Game menu";
			add_text(m_compiled, static_cast<s16>(x + pad), static_cast<s16>(y + pad), card_w - 2 * pad - 30, title_h, title, title_pt, ink);
			add_icon(m_compiled, static_cast<s16>(x + card_w - pad - 18), static_cast<s16>(y + pad + (title_h - 18) / 2), 18, "xmark", ink);
			add_text(m_compiled, static_cast<s16>(x + pad), static_cast<s16>(y + pad + title_h), card_w - 2 * pad, caption_h,
				g_kraken_started_by_arcadia ? "ARCADIA / KRAKEN" : "KRAKEN", caption_pt, grey);

			if (m_view == view::tiles && !m_notice.empty())
				add_text(m_compiled, static_cast<s16>(x + pad), static_cast<s16>(y + card_h + gap), card_w - 2 * pad, 36, m_notice, detail_pt, white);

			const s16 body_y = static_cast<s16>(y + header_h);
			if (m_view == view::tiles)
				build_tiles(m_compiled, static_cast<s16>(x + pad), body_y, card_w - 2 * pad);
			else
				build_page(m_compiled, static_cast<s16>(x + pad), body_y, card_w - 2 * pad);

			m_dirty = false;
		}

		compiled_resource game_menu_dialog::get_compiled()
		{
			if (!visible)
			{
				return {};
			}

			compiled_resource result;
			std::lock_guard lock(m_mutex);

			if (m_view == view::settings && m_settings)
			{
				// RPCS3's own settings pages, full screen, as its home menu shows them
				overlay_element dim(virtual_width, virtual_height);
				dim.back_color = { 0.f, 0.f, 0.f, 0.85f };
				result.add(dim.get_compiled());

				label heading;
				heading.set_font(20);
				heading.set_pos(20, 37);
				heading.set_text("Game menu  >  Settings");
				heading.auto_resize();
				heading.back_color.a = 0.f;
				result.add(heading.get_compiled());

				result.add(m_settings->get_compiled());
			}
			else
			{
				if (m_dirty)
				{
					build();
				}
				result.add(m_compiled);
			}

			fade_animation.apply(result);
			return result;
		}

		error_code game_menu_dialog::show(std::function<void(s32 status)> on_close)
		{
			visible = false;

			fade_animation.current = color4f(0.f);
			fade_animation.end = color4f(1.f);
			fade_animation.active = true;

			this->on_close = std::move(on_close);
			visible = true;
			s_close_requested = false;

			const auto notify = std::make_shared<atomic_t<u32>>(0);
			auto& overlayman = g_fxo->get<display_manager>();

			overlayman.attach_thread_input(
				uid, "Game menu",
				[notify]() { *notify = true; notify->notify_one(); },
				nullptr,
				[this]()
				{
					return run_input_loop([this]()
					{
						// Escape in the game window acts like B.
						if (s_close_requested.exchange(false))
						{
							on_button_pressed(pad_button::ps, false);
						}
						return true;
					});
				}
			);

			// The game pauses while the menu is open.
			Emu.BlockingCallFromMainThread([]()
			{
				Emu.Pause(false, false);
			});

			while (!Emu.IsStopped() && !*notify)
			{
				notify->wait(false, atomic_wait_timeout{1'000'000});
			}

			return CELL_OK;
		}
	}
}
