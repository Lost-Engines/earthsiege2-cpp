#include "shell_runtime.h"
#include "audio_output.h"
#include "media/movie.h"
#include "mission_window.h"
#include "shell/frontend.h"
#include "resources/strings.h"
#include "simulation/demo_playback.h"
#include <algorithm>
#include <ctime>
#include <deque>
#include <fstream>
#include <iostream>
#include <optional>
namespace earthsiege2 {
namespace {
auto find_file(std::filesystem::path base, std::string const &name) -> std::filesystem::path {
  if(!std::filesystem::is_directory(base))
    return {};
  for(auto const &entry : std::filesystem::directory_iterator{base})
    if(normalise_path(entry.path().filename().string()) == normalise_path(name))
      return entry.path();
  return {};
}
auto media_file(std::filesystem::path root, std::string const &name) -> std::filesystem::path {
  for(auto base : {root, root.parent_path()})
    if(auto folder = find_file(base, "AVI"); !folder.empty())
      if(auto file = find_file(folder, name); !file.empty())
        return file;
  return {};
}
auto file_uri(std::filesystem::path const &path) -> std::string {
  std::string result = "file://";
  for(unsigned char c : std::filesystem::absolute(path).generic_string()) {
    if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == ':' ||
       c == '-' || c == '_' || c == '.' || c == '~')
      result += char(c);
    else {
      result += '%';
      result += "0123456789ABCDEF"[c >> 4];
      result += "0123456789ABCDEF"[c & 15];
    }
  }
  return result;
}
void save_rgb(std::filesystem::path const &path, std::span<uint32_t const> pixels) {
  std::ofstream out{path, std::ios::binary};
  out << "P6\n640 480\n255\n";
  for(auto pixel : pixels) {
    out.put(char(pixel >> 16));
    out.put(char(pixel >> 8));
    out.put(char(pixel));
  }
  if(!out)
    throw std::runtime_error{"cannot write " + path.string()};
}
} // namespace
void run_shell(resource_store const &resources, shell_run_options options) {
  window display{options.scale};
  if(options.saves.empty()) {
    char *path = SDL_GetPrefPath("lost-engines", "earthsiege2");
    if(!path)
      throw std::runtime_error{SDL_GetError()};
    options.saves = path;
    SDL_free(path);
  }
  shell_frontend ui{resources, options.saves, static_cast<int16_t>(SDL_GetTicks64() & 0x7f)};
  audio_output audio{!options.no_audio};
  auto music =
      load_wave(resources.read("hmi/shell" + std::to_string(ui.start_music()) + ".wav", program::shell));
  auto press = load_wave(resources.read("hmi/gm_69.wav", program::shell));
  auto tab = load_wave(resources.read("hmi/bptlt2.wav", program::shell));
  auto startup_sound = load_wave(resources.read("hmi/lswitch2.wav", program::shell));
  uint64_t music_voice{};
  std::vector<uint64_t> effects;
  bool focused = true, running = true, skipped_intro{}, movie_finished{};
  int music_gain{};
  int simulator_launches{};
  auto fade_tick = SDL_GetTicks64();
  framebuffer frame;
  std::vector<uint32_t> canvas(640 * 480, 0xff000000u);
  std::deque<shell_movie> queue;
  if(!options.skip_intro && !options.no_movies) {
    queue.push_back({0x44});
    queue.push_back({0x45});
  }
  std::unique_ptr<movie_decoder> movie;
  std::optional<shell_movie> playing;
  std::vector<uint32_t> movie_pixels;
  int movie_width{}, movie_height{};
  double movie_deadline{};
  uint64_t movie_start{};
  auto background = [&] {
    ui.paint(frame, SDL_GetTicks());
    auto pixels = frame.pixels();
    for(size_t i = 0; i < pixels.size(); ++i)
      canvas[i] = ui.colours().colours[pixels[i]];
  };
  auto copy_movie = [&] {
    auto r = playing->area;
    for(int y = r.top; y <= r.bottom; ++y)
      for(int x = r.left; x <= r.right; ++x)
        if(x >= 0 && x < 640 && y >= 0 && y < 480)
          canvas[size_t(y) * 640 + x] =
              movie_pixels[size_t((y - r.top) * movie_height / (r.bottom - r.top + 1)) * movie_width +
                           (x - r.left) * movie_width / (r.right - r.left + 1)];
  };
  auto capture_movie = [&] {
    movie_width = movie->width();
    movie_height = movie->height();
    movie_pixels.assign(movie->pixels().begin(), movie->pixels().end());
    copy_movie();
  };
  auto end_movie = [&] {
    audio.clear_movie();
    movie.reset();
    movie_finished = false;
  };
  auto location_until = uint64_t{};
  std::optional<uint64_t> startup_start;
  bool started = options.skip_intro, switch_played{};
  std::array<bitmap, 5> startup;
  if(!options.skip_intro)
    for(int i = 0; i < 5; ++i)
      startup[i] =
          read_bitmaps(resources.read("dbm/bay2a_8" + std::to_string(i) + ".dbm", program::shell)).at(0);
  auto startup_palette = read_palette(resources.read("dpl/palette.dpl", program::shell));
  unsigned rendered{};
  SDL_StartTextInput();
  while(running) {
    auto now = SDL_GetTicks64();
    bool stop_movie{};
    SDL_Event event{};
    while(display.poll(event)) {
      if(event.type == SDL_QUIT)
        running = false;
      if(event.type == SDL_WINDOWEVENT) {
        if(event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
          focused = false;
          ui.move(-1, -1);
          audio.stop(music_voice);
          music_voice = 0;
          for(auto id : effects)
            audio.stop(id);
          effects.clear();
        }
        if(event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED)
          focused = true;
      }
      if(movie || playing || !queue.empty()) {
        if(event.type == SDL_MOUSEBUTTONDOWN ||
           (event.type == SDL_KEYDOWN &&
            (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_SPACE)))
          stop_movie = true;
        continue;
      }
      if(location_until || !started)
        continue;
      if(event.type == SDL_MOUSEMOTION)
        ui.move(event.motion.x, event.motion.y);
      if((event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) &&
         (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT)) {
        ui.mouse(event.button.x, event.button.y, event.type == SDL_MOUSEBUTTONDOWN,
                 event.button.button == SDL_BUTTON_RIGHT);
        ui.paint(frame, SDL_GetTicks()); // refresh hit rectangles for subsequent queued events
      }
      if(event.type == SDL_TEXTINPUT)
        ui.type(event.text.text);
      if(event.type == SDL_KEYDOWN) {
        if(event.key.keysym.sym == SDLK_BACKSPACE || event.key.keysym.sym == SDLK_LEFT)
          ui.erase();
        if(event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER)
          ui.enter();
      }
    }
    if(!running)
      break;
    bool in_movies = movie || playing || !queue.empty();
    int gain_target = focused && ui.options()[0] && !in_movies ? 100 : 0;
    if(now - fade_tick > 10) {
      fade_tick = now;
      music_gain += music_gain < gain_target ? 1 : music_gain > gain_target ? -1 : 0;
    }
    if(focused && !in_movies) {
      if(!music_voice)
        music_voice = audio.play(music, true, music_gain);
      else
        audio.volume(music_voice, music_gain);
    } else {
      audio.stop(music_voice);
      music_voice = 0;
    }
    for(bool click : ui.take_sounds())
      if(focused && ui.options()[1])
        effects.push_back(audio.play(click ? tab : press));
    if(effects.size() > 128)
      effects.erase(effects.begin(), effects.end() - 64);
    if(movie) {
      if(stop_movie) {
        if(playing->id == 0x44 || playing->id == 0x45)
          skipped_intro = true;
        end_movie();
      } else {
        double time = double(now - movie_start) / 1000;
        if(movie_finished) {
          if(time >= movie_deadline)
            end_movie();
        } else if(time >= movie->time()) {
          capture_movie();
          movie_deadline = movie->time() + movie->duration();
          if(!movie->next())
            movie_finished = true;
          auto samples = movie->take_audio();
          audio.append_movie(samples);
        }
      }
    }
    if(playing && !movie) {
      bool location = playing->location;
      playing.reset();
      if(location) {
        int stage = ui.current_game().career.stage;
        ui.finish_campaign_map();
        if(stage == 5)
          queue.push_back({0x55});
        else if(stage >= 1 && stage <= 4) {
          constexpr std::array names{"alph2", "delt1", "omic1", "brav1"};
          auto picture =
              read_bitmaps(resources.read(std::string{"dba/"} + names[stage - 1] + ".dba", program::shell))
                  .at(0);
          constexpr std::array palettes{"alph", "delt", "omic", "brav"};
          auto palette = read_palette(
              resources.read(std::string{"dpl/"} + palettes[stage - 1] + ".dpl", program::shell));
          frame.image(picture, 0, 0);
          for(size_t i = 0; i < canvas.size(); ++i)
            canvas[i] = palette.colours[frame.pixels()[i]];
          location_until = now + 2000;
        }
      }
    }
    if(location_until && now >= location_until)
      location_until = 0;
    if(!movie && !location_until && !queue.empty()) {
      auto request = queue.front();
      queue.pop_front();
      if(!(skipped_intro && (request.id == 0x44 || request.id == 0x45))) {
        auto path = media_file(options.data, std::string{movie_name(request.id)} + ".AVI");
        try {
          if(path.empty())
            throw std::runtime_error{"file not found"};
          movie = std::make_unique<movie_decoder>(path);
          playing = request;
          movie_start = SDL_GetTicks64();
          if(request.id == 0x44 || request.id == 0x45)
            std::fill(canvas.begin(), canvas.end(), 0xff000000u);
          else
            background();
          if(movie->next()) {
            capture_movie();
            movie_deadline = movie->time() + movie->duration();
            if(!movie->next())
              movie_finished = true;
            auto samples = movie->take_audio();
            audio.append_movie(samples);
          } else
            end_movie();
        } catch(std::exception const &e) {
          std::cerr << "Movie " << movie_name(request.id) << ": " << e.what() << '\n';
          end_movie();
        }
      }
    }
    if(!movie && !playing && queue.empty() && !location_until) {
      if(!started) {
        if(!startup_start)
          startup_start = now;
        auto index = std::min<uint64_t>((now - *startup_start) / 500, 5);
        if(index > 0 && !switch_played) {
          switch_played = true;
          if(ui.options()[1])
            effects.push_back(audio.play(startup_sound));
        }
        if(index == 5)
          started = true;
        else {
          frame.image(startup[index], 0, 0);
          for(size_t i = 0; i < canvas.size(); ++i)
            canvas[i] = startup_palette.colours[frame.pixels()[i]];
        }
      }
      if(started) {
        background();
        auto requested = ui.take_movies();
        if(!options.no_movies)
          for(auto request : requested)
            queue.push_back(request);
        switch(ui.take_action()) {
        case shell_action::quit:
          running = false;
          break;
        case shell_action::manual:
          if(!std::filesystem::exists(options.manual))
            std::cerr << "Manual not found: " << options.manual << '\n';
          else if(SDL_OpenURL(file_uri(options.manual).c_str()) != 0)
            std::cerr << "Manual: " << SDL_GetError() << '\n';
          break;
        case shell_action::credits:
          if(!options.no_movies)
            queue.push_back({0x54});
          break;
        case shell_action::mission: {
          audio.stop(music_voice);
          music_voice = 0;
          auto squad = export_squad(ui.current_game());
          auto outcome =
              play_mission(display, resources, ui.current_mission().script, squad.members, ui.mission_flags(),
                           0, {}, &audio, ui.options(), options.saves / "prefs.cfg",
                           ui.current_mission().text, options.developer, simulator_launches++);
          ui.reload_options();
          running = !outcome.closed;
          if(outcome.results)
            ui.finish_mission(*outcome.results, outcome.flags, outcome.ended && !outcome.closed);
          if(running && ui.current_page() == shell_page::main && !options.skip_intro) {
            started = switch_played = false;
            startup_start.reset();
          }
          for(auto request : ui.take_movies())
            if(!options.no_movies)
              queue.push_back(request);
          display.title("Earthsiege 2 C++");
          ui.move(-1, -1);
          background();
          break;
        }
        case shell_action::demo: {
          auto list = resources.loose_file("tapes/demolist.str");
          if(list.empty()) {
            std::cerr << "Demo recordings not found: TAPES/DEMOLIST.STR\n";
            break;
          }
          auto names = read_string_groups(read_file(list));
          if(names.empty() || names[0].empty())
            break;
          auto name = names[0][uint64_t(std::time(nullptr)) % names[0].size()].text;
          auto path = resources.loose_file("tapes/" + name + ".tap");
          if(path.empty()) {
            std::cerr << "Demo recording not found: " << name << '\n';
            break;
          }
          auto tape = read_replay(read_file(path));
          auto start = prepare_demo(tape, ui.options());
          demo_playback demo{tape};
          audio.stop(music_voice);
          music_voice = 0;
          std::cout << "Playing demo " << name << '\n';
          play_mission(display, resources, start.script, start.squad.members, start.flags, 0, {}, &audio,
                       start.options, options.saves / "prefs.cfg", {}, options.developer,
                       simulator_launches++, &demo);
          ui.reload_options();
          display.title("Earthsiege 2 C++");
          ui.move(-1, -1);
          background();
          break;
        }
        case shell_action::none:
          break;
        }
      }
    }
    display.present_rgba(canvas);
    if(options.frames && ++rendered >= options.frames)
      running = false;
    SDL_Delay(10);
  }
  SDL_StopTextInput();
  ui.persist();
  if(!options.screenshot.empty())
    save_rgb(options.screenshot, canvas);
}
} // namespace earthsiege2
