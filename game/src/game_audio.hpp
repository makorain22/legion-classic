#pragma once
// Legion Classic - what the player hears: the battle, the land, the music.
//
// Sound follows the camera. Fighting on screen is loud and sharp; fighting
// further off fades, dulls and echoes (the mixer's distance model), and when
// the battle is away from the camera altogether a far-off front - guns over
// the hills - rumbles under the ambience in proportion to how much fighting
// there is out there. The music follows the fighting near the camera: calm
// pieces while it is quiet, the battle pieces when it flares up, and back
// after a lull, with long crossfades.
//
// Part 7: the sounds are named in bank files (audio.json, then banks/*.json,
// then each mod's); the land shapes them (woods, streets and valleys ring
// differently, a hill between a fight and the camera muffles it); and the
// player's men talk - acknowledgements over the radio, shouts under fire -
// with subtitles.

#include <deque>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "pioneer/audio/acoustics.hpp"
#include "pioneer/audio/audio.hpp"
#include "pioneer/audio/bank.hpp"
#include "pioneer/audio/voice_lines.hpp"
#include "pioneer/map/map.hpp"
#include "pioneer/sim/simulation.hpp"

namespace legion {

struct AudioVolumes {
  float master = 0.85f, sfx = 1.0f, voice = 0.9f, music = 0.6f, ambience = 0.8f, ui = 0.8f;
};

// What moves and burns near the camera, gathered by the scene a few times a second.
struct AudioBeds {
  int tracked = 0, wheeled = 0, marching = 0, burning = 0, afloat = 0;  // afloat: amphibians in the water (9.19)
  float trackedX = 0, trackedY = 0, wheeledX = 0, wheeledY = 0, marchX = 0, marchY = 0, fireX = 0, fireY = 0;  // tiles
  float afloatX = 0, afloatY = 0;
  int rain = 0;  // 0 dry, 1 rain, 2 storm (9.22)
};

enum class MusicMood { None, Menu, Calm, Battle, Victory, Defeat };

class GameAudio {
 public:
  GameAudio();
  ~GameAudio();
  // `dirs`: audio folders, base first, mods after (a later folder's file wins).
  bool init(const std::vector<std::string>& dirs, std::string& error);
  bool deviceOpen() const { return device_.isOpen(); }
  // Showcase sound tracks: no sound card; whoever records calls mixer().mix() once a frame.
  static bool sCapture;
  bool live() const { return sCapture || device_.isOpen(); }
  pioneer::audio::Mixer& mixer() { return *mixer_; }

  void setVolumes(const AudioVolumes& v);
  void setBiome(pioneer::Biome b);
  // The battlefield: its acoustics are worked out from the map (and again when buildings change).
  void setMap(const pioneer::Map* map);
  // Which voices speak for the player: the army's voice set (its "voices" in
  // factions.json) when given, else audio.json's "factions" map, else its default.
  void setVoiceFaction(const std::string& faction, const std::string& voiceSet = std::string());
  // Music the player's army favours ("music" in factions.json: track titles or
  // file names): picked first, two times in three, when its mood comes round.
  void setFavouredMusic(const std::vector<std::string>& names) { favouredMusic_ = names; }
  void setVoiceOptions(bool voiceLines, bool subtitles) {
    voiceLines_ = voiceLines;
    subtitles_ = subtitles;
  }
  // One of the player's men says a cue ("move", "incoming"); positional when `at` is.
  pioneer::audio::VoiceDirector::Said say(const std::string& cue, const pioneer::audio::Emitter& at = {});
  std::vector<pioneer::audio::Subtitle> subtitles() const;
  const std::string& voiceSet() const { return voiceSet_; }
  // Plays a named sound (audio.json). Positional when `at` is.
  pioneer::audio::VoiceId play(const std::string& name, const pioneer::audio::Emitter& at = {}, float volume = 1.0f);
  void ui(const char* name) { play(name); }

  // One simulation event, seen from `player`'s seat.
  void onEvent(const pioneer::SimEvent& ev, const pioneer::Simulation& sim, uint8_t player, bool playing);
  // An order given by the player: `infantry` and `vehicles` in it, where they are (tiles).
  void onOrder(bool attack, int infantry, int vehicles, float x, float y);
  // The battle is over for the player: a fanfare or a lament, then quiet music.
  void endOfBattle(bool won);

  // Once a frame. `menu`: the main menu is up (the battle behind it is muffled, the menu theme plays).
  // `overlay`: an in-game menu or pause. `speed`: game speed (sounds thin out when it is high).
  void update(float dt, const pioneer::audio::Listener& ear, bool menu, bool overlay, bool paused, float speed,
              const AudioBeds& beds);
  // A fresh battle (new map, loaded game): calm music, no lingering fights.
  void newBattle();
  // A mission script picks the music: a mood ("calm", "battle", "victory",
  // "defeat", "menu") or a piece by title or file name, held until the script
  // lets go (empty: the music follows the fighting again).
  void scriptMusic(const std::string& what);
  MusicMood mood() const { return mood_; }
  float nearIntensity() const { return near_; }
  float farIntensity() const { return far_; }
  std::string nowPlaying() const { return nowPlaying_; }
  const pioneer::audio::SoundBank& bank() const { return bank_; }
  const pioneer::audio::VoiceLines& voices() const { return voices_; }
  std::shared_ptr<const pioneer::audio::Acoustics> acoustics() const { return acoustics_; }
  const std::vector<std::string>& bankFiles() const { return bankFiles_; }
  // The bank files the game reads from these audio folders, in order.
  static std::vector<std::string> bankFilesIn(const std::vector<std::string>& dirs);
  // Acoustics on or off (console audio.acoustics): off, every sound rings in the open-ground hall.
  void setAcousticsEnabled(bool on);
  // The tool windows (part 9): a sound file, or an event as it is being
  // edited, played at once and not placed. `diskPathOf` turns a file named
  // in a bank into a path on disk. Files are kept loaded by path.
  pioneer::audio::VoiceId previewFile(const std::string& diskPath, pioneer::audio::Bus bus = pioneer::audio::Bus::Ui,
                                      float volume = 1.0f, float pitch = 1.0f, bool loop = false);
  pioneer::audio::VoiceId previewEvent(const pioneer::audio::SoundEvent& e,
                                       const std::function<std::string(const std::string&)>& diskPathOf);
  void stopPreview();
  const pioneer::audio::Listener& ear() const { return ear_; }
  bool acousticsEnabled() const { return acousticsOn_; }

 private:
  struct Track {
    std::string file, title;
    float volume = 1;
    std::shared_ptr<const std::vector<uint8_t>> bytes;
  };
  std::string resolve(const std::string& rel) const;
  void rebuildAcoustics();
  void startMusic(MusicMood m, float fade);
  void bed(pioneer::audio::VoiceId& v, const char* name, bool on, float volume, float x, float y, bool positional, float fade);
  void addHeat(float x, float y, float weight);

  std::unique_ptr<pioneer::audio::Mixer> mixer_;
  pioneer::audio::AudioDevice device_;
  std::vector<std::string> dirs_;
  pioneer::audio::SoundBank bank_;
  std::unique_ptr<pioneer::audio::EventPlayer> events_;
  pioneer::audio::VoiceLines voices_;
  std::unique_ptr<pioneer::audio::VoiceDirector> director_;
  std::unordered_map<std::string, std::string> factionVoices_;  // faction -> voice set
  std::string voiceSet_;
  std::vector<std::string> favouredMusic_;
  bool voiceLines_ = true, subtitles_ = true;
  std::vector<std::string> bankFiles_;
  const pioneer::Map* map_ = nullptr;
  std::shared_ptr<pioneer::audio::Acoustics> acoustics_;
  bool acousticsOn_ = true;
  uint32_t mapRevision_ = 0;
  float acousticsCheck_ = 0;
  double lastIncoming_ = -10, lastManDown_ = -10;
  std::unordered_map<std::string, std::vector<Track>> playlists_;
  std::unordered_map<std::string, int> previewSounds_;  // disk path -> mixer sound (tool windows)
  std::vector<pioneer::audio::VoiceId> previewVoices_;
  std::unordered_map<std::string, int> ambience_;  // biome id -> sound
  std::unordered_map<std::string, std::string> ambienceFiles_;  // biome id -> file (the last bank naming it wins)
  std::unordered_map<std::string, nlohmann::json> musicLists_;  // mood -> tracks (likewise)
  int battleBed_ = -1;
  pioneer::audio::Listener ear_;
  double now_ = 0;
  std::mt19937 rng_{1940};
  float speed_ = 1.0f;
  // Fighting: near the camera and anywhere, decaying (events a second, weighted by size).
  float near_ = 0, far_ = 0;
  float farX_ = 0, farY_ = 0;  // where the far fighting is, roughly
  float quiet_ = 0;            // seconds since the fighting near the camera died down
  float gapLeft_ = -1;         // silence still to come before the next calm piece (-1: not counting)
  MusicMood mood_ = MusicMood::None;
  std::string lastTrack_, nowPlaying_;
  float musicVolume_ = 1;
  double lastOrderSound_ = -10, lastWhistle_ = -10, lastWhiz_ = -10, lastShellIn_ = -10;
  pioneer::audio::VoiceId ambienceVoice_ = 0, battleVoice_ = 0, tankVoice_ = 0, truckVoice_ = 0, marchVoice_ = 0, fireVoice_ = 0,
                              afloatVoice_ = 0, rainVoice_ = 0, stormVoice_ = 0;
  // Sounds due a little later (9.22): a shell's whistle just before it lands. Times in game seconds.
  struct Due {
    double at;
    std::string name;
    pioneer::audio::Emitter where;
  };
  std::vector<Due> due_;
  double gameNow_ = 0;  // seconds of game time heard so far (now_ scaled by the game speed)
  pioneer::Biome biome_ = pioneer::Biome::Temperate;
  int ambienceSound_ = -1;
  bool menu_ = false;
  bool scripted_ = false;       // a mission script holds the music
  const Track* scriptTrack_ = nullptr;  // ... on this piece (else on the mood's playlist)
};

}  // namespace legion
