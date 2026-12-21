#include "sqlite3.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
static void check(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}
static unsigned short u16(const unsigned char* p) {
  return p[0] | (p[1] << 8);
}
static unsigned int u32(const unsigned char* p) {
  return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<unsigned int>(p[3]) << 24);
}
int main(int argc, char** argv) {
  check(argc == 2, "asset directory argument");
  std::string root = argv[1];
  sqlite3* db = nullptr;
  check(sqlite3_open_v2((root + "/databases/default/database.sqlite").c_str(), &db,
                        SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK,
        "original database opens read-only");
  sqlite3_stmt* teams = nullptr;
  check(sqlite3_prepare_v2(db, "select id,tactics_xml from teams order by name", -1, &teams,
                           nullptr) == SQLITE_OK,
        "team inspector data columns exist");
  int clubs = 0, players = 0;
  while (sqlite3_step(teams) == SQLITE_ROW) {
    clubs++;
    int id = sqlite3_column_int(teams, 0);
    sqlite3_stmt* squad = nullptr;
    std::string sql =
        "select firstname,lastname,role from players where team_id=" + std::to_string(id) +
        " order by formationorder,id";
    check(sqlite3_prepare_v2(db, sql.c_str(), -1, &squad, nullptr) == SQLITE_OK,
          "production roster query prepares");
    int count = 0;
    while (sqlite3_step(squad) == SQLITE_ROW) {
      check(sqlite3_column_text(squad, 1) != nullptr, "player name exists");
      count++;
    }
    check(count > 0, "every displayed club has a real squad");
    players += count;
    sqlite3_finalize(squad);
  }
  sqlite3_finalize(teams);
  sqlite3_close(db);
  check(clubs > 0, "real clubs in database");
  const char* sounds[] = {"ballsound.wav", "click.wav", "crowd01.wav",  "crowd02.wav",
                          "goalpost.wav",  "hover.wav", "whistle2.wav", "whistle3.wav"};
  for (const auto* name : sounds) {
    std::ifstream stream(root + "/media/sounds/" + name, std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(stream)), {});
    check(bytes.size() > 44 && !std::memcmp(bytes.data(), "RIFF", 4) &&
              !std::memcmp(bytes.data() + 8, "WAVE", 4),
          "packaged WAV header valid");
    bool format = false, data = false;
    size_t offset = 12;
    while (offset + 8 <= bytes.size()) {
      unsigned int size = u32(bytes.data() + offset + 4);
      check(size <= bytes.size() - offset - 8, "WAV chunk stays within data");
      if (!std::memcmp(bytes.data() + offset, "fmt ", 4)) {
        check(size >= 16, "PCM format header size");
        const auto* p = bytes.data() + offset + 8;
        check(u16(p) == 1 && (u16(p + 2) == 1 || u16(p + 2) == 2) &&
                  (u16(p + 14) == 8 || u16(p + 14) == 16),
              "audio renderer supports packaged PCM format");
        check(u32(p + 4) > 0, "sample frequency valid");
        format = true;
      }
      if (!std::memcmp(bytes.data() + offset, "data", 4)) {
        check(size > 0, "nonempty PCM data");
        data = true;
      }
      offset += 8 + size + (size & 1);
    }
    check(format && data, "WAV has supported format and actual sound data");
  }
  std::printf(
      "PASS: %d real clubs, %d roster players and 8 supported packaged WAV effects; database opened read-only\n",
      clubs, players);
}
