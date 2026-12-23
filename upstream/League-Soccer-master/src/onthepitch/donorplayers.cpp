// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "donorplayers.hpp"
#include "donorformat.hpp"
#include "donorocclusion.hpp"
#include "donorkit.hpp"
#include "squadbody.hpp"
#include "data/donorcatalog.hpp"
#include "data/teamdata.hpp"
#include "gamedefines.hpp"
#include "base/utils.hpp"
#include "base/sdl_surface.hpp"
#include "managers/resourcemanagerpool.hpp"
#include <cctype>
#include <algorithm>
#include <cstring>
#include <chrono>
#include <functional>
#include <cmath>
#include <memory>

namespace ufg {
using namespace blunted;
namespace {
std::string Lower(std::string name) {
  for (char& c : name)
    if (static_cast<unsigned char>(c) < 128)
      c = std::tolower(c);
  return name;
}
std::map<std::string, std::map<Vector3, Vector3>> cachedWeights;
std::map<std::string, DonorVisualRig> cachedRigs;
std::string ReadBinary(const std::string& filename) {
  SDL_RWops* file = SDL_RWFromFile(filename.c_str(), "rb");
  if (!file)
    throw std::runtime_error("Missing donor model: " + filename);
  const Sint64 size = SDL_RWsize(file);
  if (size < 16 || size > 64 * 1024 * 1024) {
    SDL_RWclose(file);
    throw std::runtime_error("Invalid donor file size");
  }
  std::string bytes(size, '\0');
  const size_t count = SDL_RWread(file, &bytes[0], 1, bytes.size());
  SDL_RWclose(file);
  if (count != bytes.size())
    throw std::runtime_error("Incomplete donor model read");
  return bytes;
}
// 2027.59 what a part is made of, for the player shader (mobile.frag, materialparams.x): print .03, cloth .06,
// skin .10, hair .14, boots .18, eyes .22 - told by its picture and where on the body it is.
template <class Part>
float DonorSurface(const Part& part) {
  const std::string& name = part.texture;
  if (name.find("ufg_numbers") != std::string::npos)
    return .03f;  // printed on the shirt: its folds, but no holes
  if (name.find("_kit_") != std::string::npos ||
      name.find("_clubkit_") != std::string::npos)
    return .06f;
  float low = 9.f, high = -9.f;
  for (const auto& v : part.vertices) {
    low = std::min(low, v.data[2]);
    high = std::max(high, v.data[2]);
  }
  if (high < .2f)
    return .18f;
  if (low > 1.70f && high < 1.80f)
    return .22f;
  return low > 1.55f ? .14f : .10f;
}
Vector3 V(const DonorVertex& vertex, int at) {
  return Vector3(vertex.data[at], vertex.data[at + 1], vertex.data[at + 2]);
}
void Build(DonorAsset source, const std::vector<std::vector<uint8_t>>& shade, GeometryData* geometry) {
  // 2027.19: parts that share a texture are one draw (football_player came as 9 parts over 4
  // textures; every part is a separate skinned draw call with its own bone upload).
  DonorAsset asset;
  // The number of a vertex in `shades`, kept through the merging below.
  std::vector<std::vector<uint8_t>> shades;
  for (size_t p = 0; p < source.parts.size(); p++) {
    const auto& part = source.parts[p];
    const auto dark = p < shade.size() ? shade[p] : std::vector<uint8_t>(part.vertices.size(), 0);
    auto same = std::find_if(asset.parts.begin(), asset.parts.end(),
                             [&](const auto& p) { return p.texture == part.texture; });
    if (same == asset.parts.end()) {
      asset.parts.push_back(part);
      shades.push_back(dark);
      continue;
    }
    const auto base = static_cast<decltype(same->indices)::value_type>(same->vertices.size());
    same->vertices.insert(same->vertices.end(), part.vertices.begin(), part.vertices.end());
    for (auto index : part.indices)
      same->indices.push_back(index + base);
    auto& all = shades[size_t(same - asset.parts.begin())];
    all.insert(all.end(), dark.begin(), dark.end());
  }
  for (size_t p = 0; p < asset.parts.size(); p++) {
    const auto& part = asset.parts[p];
    const size_t points = part.indices.size(), stream = points * 3;
    float* mesh = new float[stream * 5];
    for (size_t t = 0; t < points; t += 3) {
      const auto& a = part.vertices[part.indices[t]];
      const auto& b = part.vertices[part.indices[t + 1]];
      const auto& c = part.vertices[part.indices[t + 2]];
      const Vector3 ab = V(b, 0) - V(a, 0), ac = V(c, 0) - V(a, 0);
      const float du1 = b.data[6] - a.data[6], dv1 = b.data[7] - a.data[7],
                  du2 = c.data[6] - a.data[6], dv2 = c.data[7] - a.data[7];
      const float divisor = du1 * dv2 - du2 * dv1;
      const Vector3 tangent =
          std::fabs(divisor) > .00000001f
              ? ((ab * dv2 - ac * dv1) / divisor).GetNormalized(Vector3(1, 0, 0))
              : Vector3(1, 0, 0);
      const Vector3 bitangent =
          std::fabs(divisor) > .00000001f
              ? ((ac * du1 - ab * du2) / divisor).GetNormalized(Vector3(0, 1, 0))
              : Vector3(0, 1, 0);
      for (size_t corner = 0; corner < 3; corner++) {
        const auto& v = part.vertices[part.indices[t + corner]];
        const size_t at = (t + corner) * 3;
        std::memcpy(mesh + at, v.data.data(), 12);
        std::memcpy(mesh + stream + at, v.data.data() + 3, 12);
        mesh[stream * 2 + at] = v.data[6];
        mesh[stream * 2 + at + 1] = v.data[7];
        mesh[stream * 2 + at + 2] = shades[p][part.indices[t + corner]] / 255.f;  // mobile.frag: open
        std::memcpy(mesh + stream * 3 + at, tangent.coords, 12);
        std::memcpy(mesh + stream * 4 + at, bitangent.coords, 12);
      }
    }
    Material material{};
    material.diffuseTexture = ResourceManagerPool::GetInstance()
                                  .GetManager<Surface>(e_ResourceType_Surface)
                                  ->Fetch(part.texture, true, true);
    material.shininess = DonorSurface(part);
    material.specular_amount = .003f;
    material.self_illumination = Vector3(0);
    geometry->AddTriangleMesh(material, mesh, int(stream * 5), {});
  }
  geometry->SetDynamic(true);
}
}
std::string DonorModelFor(const std::string& text) {
  const auto n = Lower(text);
  if (n.find("izzat.j") != std::string::npos)
    return "vratar";
  if (n.find("izzatjon") != std::string::npos)
    return "izzat";
  if (n.find("abduholiq") != std::string::npos || n.find("abdukholiq") != std::string::npos)
    return "sunnat";
  if (n.find("mbapp") != std::string::npos)
    return "mbappe";
  if (n.find("vinicius") != std::string::npos || n.find("vinícius") != std::string::npos ||
      n.find("vini") != std::string::npos)
    return "vini";
  if (n.find("carvajal") != std::string::npos)
    return "carvajal";
  if (n.find("courtois") != std::string::npos || n.find("curtua") != std::string::npos)
    return "courtois";
  if (n.find("rudiger") != std::string::npos || n.find("rüdiger") != std::string::npos)
    return "rudiger";
  if (n.find("tchouam") != std::string::npos || n.find("tchuam") != std::string::npos)
    return "tchouameni";
  if (n.find("valverde") != std::string::npos)
    return "valverde";
  if (n.find("messi") != std::string::npos)
    return "messi";
  if (n.find("bellingham") != std::string::npos || n.find("jude") != std::string::npos)
    return "bellingham";
  if (n.find("ronaldo") != std::string::npos)
    return "ronaldo";
  if (n.find("neymar") != std::string::npos)
    return "neymar";
  return "hammaga";  // "no own body": replaced by GenericDonorModel at load
}
// 2027.46: the owner's three squad bodies replace the old generic pair - generic_mp (man_player,
// the moustached man the referees wore too) and generic_fp (squadbody.hpp).
std::string GenericDonorModel(int databaseID) {
  return SquadBodyFor(databaseID);
}
std::string OfficialDonorModel(int index) {
  return OfficialBodyFor(index);
}
std::string DonorAvatarFor(const std::string& text) {
  const auto n = Lower(text);
  std::string avatar;
  for (const auto* key : {"mendy", "militao", "valverde", "tchouameni", "bellingham", "carvajal",
                          "mbappe", "courtois", "rudiger"})
    if (n.find(key) != std::string::npos) {
      avatar = key;
      break;
    }
  if (n.find("vinicius") != std::string::npos || n.find("vinícius") != std::string::npos ||
      n.find("vini") != std::string::npos)
    avatar = "vini";
  return avatar.empty() ? "" : "media/avatars/" + avatar + ".png";
}
const DonorVisualRig* DonorRigFor(PlayerData* player) {
  const auto* card = FindDonorCard(player->GetDatabaseID());
  auto model =
      card ? card->model : DonorModelFor(player->GetFirstName() + " " + player->GetLastName());
  if (model == "hammaga")
    model = GenericDonorModel(player->GetDatabaseID());
  auto found = cachedRigs.find(model);
  return found == cachedRigs.end() || !found->second.present ? nullptr : &found->second;
}
// 2026.21.11: 1645 of the 1660 catalogue players share the generic "hammaga" body, so the
// whole squad looked like clones. Each such player now gets one of 4 skin tones x 4 hair
// colours (stable per database ID). Variants are recoloured copies of the original textures,
// built once per variant: body/face 1024 px, hair 512 px (~18 MB for all variants).
namespace {
struct Tint {
  float r, g, b;
};
constexpr Tint kSkinTones[4] = {{1.f, 1.f, 1.f}, {.86f, .77f, .70f}, {.64f, .52f, .44f}, {.43f, .33f, .28f}};
constexpr Tint kHairTints[4] = {{1.f, 1.f, 1.f}, {.32f, .28f, .26f}, {.62f, .47f, .36f}, {1.36f, 1.26f, .96f}};
boost::intrusive_ptr<Resource<Surface>> Recoloured(boost::intrusive_ptr<Resource<Surface>> base,
                                                   const std::string& key, const Tint& tint,
                                                   bool skinOnly, int maxSize) {
  auto manager = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface);
  bool exists = false;
  auto out = manager->Fetch(base->GetIdentString() + "__look_" + key, false, exists, true);
  if (exists)
    return out;
  SDL_Surface* input = base->GetResource()->GetData();
  const int step = std::max(1, input->w / maxSize);
  SDL_Surface* result = CreateSDLSurface(input->w / step, input->h / step);
  for (int y = 0; y < result->h; y++)
    for (int x = 0; x < result->w; x++) {
      Uint8 r, g, b, a;
      SDL_GetRGBA(sdl_getpixel(input, x * step, y * step), input->format, &r, &g, &b, &a);
      float k = 1.f;
      if (skinOnly) {
        // Skin: warm hue (r > g > b) with some saturation; eyes, teeth and the grey
        // underwear keep their colours.
        const float sat = float(r - b) / std::max(1, int(r));
        k = r > g && r >= b && sat > .08f ? std::min(1.f, (sat - .08f) / .10f) : 0.f;
      }
      auto mix = [&](Uint8 v, float t) {
        return Uint8(std::clamp(v * (1.f - k) + std::min(255.f, v * t) * k, 0.f, 255.f));
      };
      sdl_putpixel(result, x, y, SDL_MapRGBA(result->format, mix(r, tint.r), mix(g, tint.g), mix(b, tint.b), a));
    }
  out->GetResource()->SetData(result);
  return out;
}
// 2027.17: boot colourways (base colour, accent for the dark details), shared by every player
// who draws the same one; the boot's own light/dark pattern (logo, stripes, sole) is kept.
// 2027.18: eight colourways that read apart on the pitch; the models' own boots (a busy red and
// black check on football_player) are no longer used.
constexpr int kBootColourways = 8;
constexpr int kOfficialBoots = kBootColourways;  // plain black, referees only
constexpr Tint kBootBase[kBootColourways + 1] = {{22, 22, 26},   {240, 238, 232}, {26, 86, 214},
                                                 {246, 100, 22}, {204, 26, 34},   {206, 244, 44},
                                                 {236, 82, 150}, {170, 174, 182}, {30, 30, 34}};
constexpr Tint kBootAccent[kBootColourways + 1] = {{198, 250, 42}, {204, 164, 56}, {242, 242, 246},
                                                   {18, 26, 64},   {22, 22, 24},  {24, 24, 26},
                                                   {26, 26, 32},   {226, 40, 40}, {14, 14, 16}};
boost::intrusive_ptr<Resource<Surface>> BootColourway(boost::intrusive_ptr<Resource<Surface>> base,
                                                      int variant, int maxSize) {
  auto manager = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface);
  bool exists = false;
  auto out = manager->Fetch(base->GetIdentString() + "__boots_" + std::to_string(variant), false,
                            exists, true);
  if (exists)
    return out;
  SDL_Surface* input = base->GetResource()->GetData();
  const int step = std::max(1, input->w / maxSize);
  SDL_Surface* result = CreateSDLSurface(input->w / step, input->h / step);
  const Tint& b = kBootBase[variant];
  const Tint& a = kBootAccent[variant];
  for (int y = 0; y < result->h; y++)
    for (int x = 0; x < result->w; x++) {
      Uint8 r, g, bl, al;
      SDL_GetRGBA(sdl_getpixel(input, x * step, y * step), input->format, &r, &g, &bl, &al);
      const float l = (.2126f * r + .7152f * g + .0722f * bl) / 255.f;
      float t = std::clamp((l - .22f) / .38f, 0.f, 1.f);
      t = t * t * (3 - 2 * t);
      const float lit = .62f + .45f * l;
      auto mix = [&](float accent, float colour) {
        return Uint8(std::clamp((accent * (1 - t) + colour * t) * lit, 0.f, 255.f));
      };
      sdl_putpixel(result, x, y, SDL_MapRGBA(result->format, mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), al));
    }
  out->GetResource()->SetData(result);
  return out;
}
}  // namespace
void ApplyGenericLook(std::vector<MaterializedTriangleMesh>& parts, int databaseID) {
  unsigned h = unsigned(databaseID) * 2654435761u;
  h ^= h >> 13;
  // 2027.17: tones 0-1 (light) for 70 %, tone 2 (tan) 18 %, tone 3 (dark) 12 % - with equal odds
  // half the generic players came out dark-skinned.
  const unsigned roll = h % 100;
  const int tone = roll < 42 ? 0 : roll < 70 ? 1 : roll < 88 ? 2 : 3, hair = (h / 100) % 4;
  const int boots = int((h / 400) % kBootColourways);
  for (auto& part : parts) {
    auto texture = part.material.diffuseTexture;
    if (!texture)
      continue;
    const std::string& name = texture->GetIdentString();
    // Skin textures (the skinOnly recolour only touches warm skin pixels, so the shared
    // football_player atlas keeps its hair and boots); man_player has a separate hair texture.
    const bool skin = name.find("donor_generic_fp_skin_0") != std::string::npos ||
                      name.find("donor_generic_mp_skinatlas.") != std::string::npos ||  // 2027.19
                      name.find("donor_generic_mp_skin_1.") != std::string::npos ||
                      name.find("donor_generic_mp_skin_2.") != std::string::npos ||
                      name.find("donor_generic_mp_skin_3.") != std::string::npos ||
                      name.find("donor_generic_mp_skin_4.") != std::string::npos ||
                      name.find("donor_hammaga_skin_0") != std::string::npos;
    // 2027.46: the squad bodies' hair (prepare_squad.py material 9): Luka's brown hair gets the
    // dark, chestnut and fair variants; the black hair of the others barely changes.
    const bool squadHair = name.find("donor_squad_") != std::string::npos &&
                           name.find("_skin_9.") != std::string::npos;
    const bool hairTexture = squadHair || name.find("donor_generic_mp_skin_16") != std::string::npos ||
                             name.find("donor_hammaga_skin_1") != std::string::npos ||
                             name.find("donor_hammaga_skin_2") != std::string::npos;
    const bool bootTexture = name.find("donor_generic_fp_skin_2.") != std::string::npos ||
                             name.find("donor_generic_mp_skin_15.") != std::string::npos;
    if (bootTexture && boots >= 0)
      // 512: a colourway is a copy of the whole atlas (the boots' UVs are spread over it);
      // eight at 1024 would take 32 MB, at 512 they take 8 MB.
      part.material.diffuseTexture = BootColourway(texture, boots, 512);
    else if (skin && tone)
      part.material.diffuseTexture =
          Recoloured(texture, "tone" + std::to_string(tone), kSkinTones[tone], true, 1024);
    else if (hairTexture && hair)
      part.material.diffuseTexture =
          Recoloured(texture, "hair" + std::to_string(hair), kHairTints[hair], false, 512);
  }
}
void ApplyOfficialLook(std::vector<MaterializedTriangleMesh>& parts) {
  for (auto& part : parts) {
    auto texture = part.material.diffuseTexture;
    if (texture && texture->GetIdentString().find("donor_generic_fp_skin_2.") != std::string::npos)
      part.material.diffuseTexture = BootColourway(texture, kOfficialBoots, 512);  // black boots
  }
}
// Measured per-model nose-up sole tilt in bind pose (radians), from tools/models/ufgp.py scan.
float DonorBootSoleTiltRad(const std::string& model) {
  if (model == "neymar") return 0.407f;              // +23.3 deg
  if (model == "generic_fp") return 0.382f;          // +21.9 deg
  if (model == "ronaldo") return 0.351f;             // +20.1 deg
  if (model == "Izzatjon_Character" || model == "model") return 0.297f; // +17.0 deg
  if (model == "izzat") return 0.267f;               // +15.3 deg
  if (model == "ron" || model == "vratar") return 0.265f; // +15.2 deg
  if (model == "squad_amir") return 0.170f;          // +9.7 deg (2027.56: 31 cm boot)
  if (model == "squad_luka" || model == "squad_marcus") return 0.168f; // +9.6 deg
  if (model == "mbappe") return 0.241f;              // +13.8 deg
  return 0.239f;                                     // +13.7 deg (standard 13 models)
}
float DonorBootSoleTiltForPlayer(PlayerData* player) {
  if (!player) return 0.239f;
  const auto* card = FindDonorCard(player->GetDatabaseID());
  auto model =
      card ? card->model : DonorModelFor(player->GetFirstName() + " " + player->GetLastName());
  if (model == "hammaga")
    model = GenericDonorModel(player->GetDatabaseID());
  return DonorBootSoleTiltRad(model);
}
bool AttachDonorPlayer(PlayerData* player, int instanceID, Geometry* geometry,
                       std::map<Vector3, Vector3>& colors, int shirtNumber) {
  const auto* card = FindDonorCard(player->GetDatabaseID());
  auto model =
      card ? card->model : DonorModelFor(player->GetFirstName() + " " + player->GetLastName());
  const bool generic = model == "hammaga";
  if (generic)
    model = GenericDonorModel(player->GetDatabaseID());
  if (!AttachDonorModel(model, instanceID, geometry, colors, shirtNumber))
    return false;
  if (generic)
    ApplyGenericLook(geometry->GetGeometryData()->GetResource()->GetTriangleMeshesRef(),
                     player->GetDatabaseID());
  return true;
}
namespace {
// The number layer (tools/models/shirt_numbers.py): u = 2 * slot + local u in the original
// geometry; slots 0-2 back (tens, units, single), 3-5 chest, 6-8 shorts. The atlas has 16
// cells: the digits 0-9, then empty cells.
void ApplyShirtNumber(std::vector<MaterializedTriangleMesh>& instance,
                      const std::vector<MaterializedTriangleMesh>& original, int number) {
  for (size_t p = 0; p < instance.size() && p < original.size(); p++) {
    const auto& texture = original[p].material.diffuseTexture;
    if (!texture || texture->GetIdentString().find("ufg_numbers") == std::string::npos)
      continue;
    const int stream = original[p].verticesDataSize / 5;
    const float* from = original[p].vertices + stream * 2;
    float* to = instance[p].vertices + stream * 2;
    for (int i = 0; i < stream; i += 3) {
      const int slot = int(std::floor(from[i] * .5f + 1e-4f));
      const float local = std::clamp(from[i] - 2.f * slot, 0.f, 1.f);
      const int kind = slot % 3;
      int cell = 10;  // empty
      if (number >= 10 && number < 100 && kind < 2)
        cell = kind == 0 ? number / 10 : number % 10;
      else if (number > 0 && number < 10 && kind == 2)
        cell = number;
      to[i] = (float(cell) + .02f + local * .96f) / 16.f;
      to[i + 1] = .01f + std::clamp(from[i + 1], 0.f, 1.f) * .98f;
    }
  }
}
}  // namespace
namespace {
std::map<int, int>& NumberOverrides() {
  static std::map<int, int> overrides;
  return overrides;
}
}  // namespace
void ShirtNumberOverride(int databaseID, int number) {
  if (number > 0 && number < 100)
    NumberOverrides()[databaseID] = number;
  else
    NumberOverrides().erase(databaseID);
}
int ShirtNumber(TeamData* team, int databaseID) {
  static std::map<std::pair<int, int>, int> numbers;
  if (auto o = NumberOverrides().find(databaseID); o != NumberOverrides().end()) {
    // The overridden player keeps his number; the team's other numbers are worked out again
    // (with his taken first), so nobody else wears it.
    // (also when he was numbered before the override, or the override changed: else a
    // team-mate could keep the same number).
    const auto own = std::make_pair(team ? team->GetDatabaseID() : 0, databaseID);
    if (team && (!numbers.count(own) || numbers[own] != o->second))
      for (auto it = numbers.begin(); it != numbers.end();)
        it = it->first.first == team->GetDatabaseID() ? numbers.erase(it) : std::next(it);
    if (team)
      numbers[std::make_pair(team->GetDatabaseID(), databaseID)] = o->second;
    return o->second;
  }
  if (!team)
    return 0;
  const auto key = std::make_pair(team->GetDatabaseID(), databaseID);
  if (auto found = numbers.find(key); found != numbers.end())
    return found->second;
  const int count = team->GetPlayerNum();
  std::vector<int> assigned(count, 0);
  std::vector<bool> used(100, false);
  used[0] = true;
  auto take = [&](int i, int n) {
    if (n > 0 && n < 100 && !used[n] && !assigned[i]) {
      assigned[i] = n;
      used[n] = true;
      return true;
    }
    return false;
  };
  // Real players keep their own number.
  static const std::map<std::string, int> known = {{"messi", 10},    {"ronaldo", 7},     {"neymar", 10},
                                                   {"mbappe", 10},   {"bellingham", 5},  {"courtois", 1},
                                                   {"carvajal", 2},  {"rudiger", 22},    {"valverde", 8},
                                                   {"vini", 7},      {"tchouameni", 14}};
  for (int i = 0; i < count; i++)
    if (auto o = NumberOverrides().find(team->GetPlayerData(i)->GetDatabaseID());
        o != NumberOverrides().end())
      take(i, o->second);
  for (int i = 0; i < count; i++)
    if (const auto* card = FindDonorCard(team->GetPlayerData(i)->GetDatabaseID()))
      if (auto k = known.find(card->model); k != known.end())
        take(i, k->second);
  static const std::map<int, std::vector<int>> byRole = {
      {e_PlayerRole_GK, {1, 13}},      {e_PlayerRole_RB, {2, 12, 22}}, {e_PlayerRole_LB, {3, 15}},
      {e_PlayerRole_CB, {4, 5, 15, 24}}, {e_PlayerRole_DM, {6, 16}},   {e_PlayerRole_CM, {8, 6, 14}},
      {e_PlayerRole_RM, {7, 17}},      {e_PlayerRole_LM, {11, 17}},    {e_PlayerRole_AM, {10, 8, 20}},
      {e_PlayerRole_CF, {9, 11, 19}}};
  for (int i = 0; i < std::min(count, 11); i++) {
    if (assigned[i])
      continue;
    auto r = byRole.find(team->GetFormationEntry(i).role);
    if (r != byRole.end())
      for (int n : r->second)
        if (take(i, n))
          break;
  }
  int next = 12;
  for (int i = 0; i < count; i++) {
    while (!assigned[i] && next < 100)
      take(i, next++);
  }
  for (int i = 0; i < count; i++)
    numbers[std::make_pair(team->GetDatabaseID(), team->GetPlayerData(i)->GetDatabaseID())] =
        assigned[i];
  return numbers[key];
}
bool AttachDonorModel(const std::string& model, int instanceID, Geometry* geometry,
                      std::map<Vector3, Vector3>& colors, int shirtNumber) {
  try {
    const std::string filename = "media/objects/players/donor/" + model + ".ufgp";
    auto manager =
        ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData);
    bool exists = false;
    auto original = manager->Fetch(filename, false, exists, true);
    if (!exists) {
      const auto asset = ParseDonorAsset(ReadBinary(filename));
      std::vector<std::vector<uint8_t>> shade;
      const std::string shadeFile = "media/objects/players/donor/" + model + ".ao";
      if (SDL_RWops* probe = SDL_RWFromFile(shadeFile.c_str(), "rb")) {
        SDL_RWclose(probe);
        shade = ParseDonorOcclusion(ReadBinary(shadeFile), asset);
      }
      Build(asset, shade, original->GetResource());
      cachedRigs[model] = asset.rig;
      auto& map = cachedWeights[model];
      for (const auto& w : asset.weights)
        map.emplace(Vector3(w[0], w[1], w[2]), Vector3(w[3], w[4], w[5]));
    }
    colors = cachedWeights.at(model);
    auto copy = manager->FetchCopy(filename, filename + "_instance_" + std::to_string(instanceID));
    ApplyShirtNumber(copy->GetResource()->GetTriangleMeshesRef(),
                     original->GetResource()->GetTriangleMeshesRef(), shirtNumber);
    geometry->SetGeometryData(copy);
    return true;
  } catch (const std::exception& error) {
    Log(e_Error, "DonorPlayers", "Attach", error.what());
    return false;
  }
}
// 2027.17: kit maps (tools/models/kit_mapping.py) send every kit texel of a generic model to
// the club kit layout (shirt front/back with sleeves, shorts, socks), so each team's real
// design lands on the 3D shirt; the shade byte keeps the model's own fabric folds.
namespace {
struct KitMap {
  int w = 0, h = 0;
  std::vector<Uint16> u, v;
  std::vector<Uint8> shade, detail;
};
const KitMap* LoadKitMap(const std::string& texture) {
  static std::map<std::string, std::unique_ptr<KitMap>> maps;
  auto found = maps.find(texture);
  if (found != maps.end())
    return found->second.get();
  auto& slot = maps[texture];
  const auto dot = texture.rfind('.');
  const std::string path =
      "media/objects/players/donor/" + texture.substr(0, dot) + ".kitmap";
  SDL_RWops* probe = SDL_RWFromFile(path.c_str(), "rb");
  if (!probe)
    return nullptr;
  SDL_RWclose(probe);
  try {
    const std::string raw = ReadBinary(path);
    if (raw.size() < 16 || raw.compare(0, 8, "UFGKMAP2") != 0)
      return nullptr;
    auto map = std::make_unique<KitMap>();
    std::memcpy(&map->w, raw.data() + 8, 4);
    std::memcpy(&map->h, raw.data() + 12, 4);
    const size_t n = size_t(map->w) * size_t(map->h);
    if (map->w <= 0 || map->h <= 0 || map->w > 4096 || map->h > 4096 || raw.size() != 16 + n * 6)
      return nullptr;
    map->u.resize(n);
    map->v.resize(n);
    map->shade.resize(n);
    map->detail.resize(n);
    const char* at = raw.data() + 16;
    for (size_t i = 0; i < n; i++, at += 6) {
      std::memcpy(&map->u[i], at, 2);
      std::memcpy(&map->v[i], at + 2, 2);
      map->shade[i] = Uint8(at[4]);
      map->detail[i] = Uint8(at[5]);
    }
    // 2027.30: texels the bake left unmapped took the model's own colours (dark green gutters on
    // generic_fp) and the shirt's triangles reach them: single holes inside a garment (221 on
    // kit_1) and the ragged edges of every UV island, which texture filtering bled into the shirt
    // as green and black dots. First the holes (three mapped neighbours or more), then UV padding:
    // three texels of the island's own mapping into the gutter around it.
    for (int pass = 0; pass < 5; pass++) {
      const int need = pass < 2 ? 3 : 1;
      const auto u = map->u;
      for (int y = 1; y + 1 < map->h; y++)
        for (int x = 1; x + 1 < map->w; x++) {
          const size_t i = size_t(y) * map->w + x;
          if (u[i] != 0xFFFF)
            continue;
          const size_t around[4] = {i - 1, i + 1, i - size_t(map->w), i + size_t(map->w)};
          int mapped = 0;
          size_t from = i;
          for (size_t k : around)
            if (u[k] != 0xFFFF) {
              mapped++;
              from = k;
            }
          if (mapped >= need) {
            map->u[i] = map->u[from];
            map->v[i] = map->v[from];
            map->shade[i] = map->shade[from];
            map->detail[i] = map->detail[from];
          }
        }
    }
    slot = std::move(map);
  } catch (const std::exception& error) {
    Log(e_Error, "DonorPlayers", "KitMap", error.what());
  }
  return slot.get();
}
SDL_Surface* MappedKit(const KitMap& map, SDL_Surface* model, SDL_Surface* kit, const Vector3& tint,
                       unsigned seed, bool wearBib = false) {
  // The club kit once into plain RGBA (bilinear sampling below reads it ~4 times per texel).
  const int kw = kit->w, kh = kit->h;
  std::vector<Uint8> rgba(size_t(kw) * kh * 4);
  for (int y = 0; y < kh; y++)
    for (int x = 0; x < kw; x++) {
      Uint8* p = &rgba[(size_t(y) * kw + x) * 4];
      SDL_GetRGBA(sdl_getpixel(kit, x, y), kit->format, p, p + 1, p + 2, p + 3);
    }
  auto texel = [&](int x, int y) {
    return &rgba[(size_t(std::clamp(y, 0, kh - 1)) * kw + std::clamp(x, 0, kw - 1)) * 4];
  };
  // A club kit drawn as one flat colour gets what a real shirt has: a contrasting collar,
  // cuffs, shorts trims and sock bands, slightly darker side panels and a subtle tonal
  // weave (one of four, per club). Designed kits are used exactly as drawn.
  double sum = 0, sum2 = 0;
  int count = 0;
  for (int y = 190; y < 400; y += 6)
    for (int x = 140; x < 370; x += 6) {
      const Uint8* q = texel(x * kw / 1024, y * kh / 1024);
      const double l = .2126 * q[0] + .7152 * q[1] + .0722 * q[2];
      sum += l;
      sum2 += l * l;
      count++;
    }
  const double mean = sum / count, spread = std::sqrt(std::max(0., sum2 / count - mean * mean));
  const bool plain = spread < 13;
  const float luma = .2126f * tint.coords[0] + .7152f * tint.coords[1] + .0722f * tint.coords[2];
  Vector3 accent = luma > 150 ? tint * .28f + Vector3(6, 8, 22)
                              : tint * .15f + Vector3(235, 235, 232) * .85f;
  const int weave = int(seed % 4);
  // 2027.30: maps baked below 1024 px (generic_mp's kits: 512 and 256) gave blocky, pixelated
  // shirts in close-ups. They are drawn at twice their size: inside a garment the template
  // position and the fold shade are interpolated between the four nearest map texels (where
  // they all belong to the same patch of the template), elsewhere the nearest texel is used.
  const int up = map.w < 1024 && map.h < 1024 ? 2 : 1;
  const int ow = map.w * up, oh = map.h * up;
  SDL_Surface* out = CreateSDLSurface(ow, oh);
  const float sx = kw / (1024.f * 64.f), sy = kh / (1024.f * 64.f);
  for (int y = 0; y < oh; y++)
    for (int x = 0; x < ow; x++) {
      const int mx = std::min(x / up, map.w - 1), my = std::min(y / up, map.h - 1);
      const size_t i = size_t(my) * map.w + mx;
      Uint8 r, g, b, a;
      if (map.u[i] == 0xFFFF) {  // boots, skin: the model's own texel
        SDL_GetRGBA(sdl_getpixel(model, x * model->w / ow, y * model->h / oh), model->format,
                    &r, &g, &b, &a);
        sdl_putpixel(out, x, y, SDL_MapRGBA(out->format, r, g, b, a));
        continue;
      }
      float mapU = map.u[i], mapV = map.v[i], mapShade = map.shade[i];
      if (up > 1) {
        const float px = (x + .5f) / up - .5f, py = (y + .5f) / up - .5f;
        const int x0 = std::clamp(int(std::floor(px)), 0, map.w - 2),
                  y0 = std::clamp(int(std::floor(py)), 0, map.h - 2);
        const float tx = std::clamp(px - x0, 0.f, 1.f), ty = std::clamp(py - y0, 0.f, 1.f);
        const size_t n[4] = {size_t(y0) * map.w + x0, size_t(y0) * map.w + x0 + 1,
                             size_t(y0 + 1) * map.w + x0, size_t(y0 + 1) * map.w + x0 + 1};
        const float wn[4] = {(1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty};
        bool same = true;
        for (size_t k : n)
          same = same && map.u[k] != 0xFFFF && std::abs(int(map.u[k]) - int(map.u[i])) < 64 * 24 &&
                 std::abs(int(map.v[k]) - int(map.v[i])) < 64 * 24;
        if (same) {
          mapU = mapV = mapShade = 0;
          for (int k = 0; k < 4; k++) {
            mapU += map.u[n[k]] * wn[k];
            mapV += map.v[n[k]] * wn[k];
            mapShade += map.shade[n[k]] * wn[k];
          }
        }
      }
      const float fx = mapU * sx - .5f, fy = mapV * sy - .5f;
      const int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
      const float tx = fx - x0, ty = fy - y0;
      float c[4] = {0, 0, 0, 0};
      const Uint8* q[4] = {texel(x0, y0), texel(x0 + 1, y0), texel(x0, y0 + 1), texel(x0 + 1, y0 + 1)};
      const float w[4] = {(1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty};
      for (int k = 0; k < 4; k++)
        for (int ch = 0; ch < 4; ch++)
          c[ch] += q[k][ch] * w[k];
      if (c[3] < 128) {  // outside the club's drawn garment: its dominant colour
        c[0] = tint.coords[0];
        c[1] = tint.coords[1];
        c[2] = tint.coords[2];
      }
      float shade = mapShade / 128.f;
      {
        // 2027.19: the knit of a match shirt - a fine piqué dot mesh and a faint diagonal twill
        // in the template's millimetre scale, so close-ups read as fabric, not paint.
        const float U = mapU / 64.f, V = mapV / 64.f;
        const float dots = std::sin(U * 2.4f) * std::sin(V * 2.4f);
        const float twill = std::sin((U + V) * 0.9f);
        shade *= 1.f - .035f * (dots * dots) + .012f * twill;
      }
      if (wearBib && c[3] >= 128) {
        const Uint8 d = map.detail[i];
        const float U = mapU / 64.f, V = mapV / 64.f;
        // Torso jersey region: paint high-visibility perforated mesh training bib (манишка).
        // Keep sleeves/cuffs edge subtle and keep shorts/socks untouched.
        if (V < 408.f && U > 95.f && U < 930.f) {
          const bool trim = (d & (1 | 2)) != 0 || (V > 394.f && V < 408.f) || (U > 95.f && U < 112.f) || (U > 912.f && U < 930.f);
          // Breathable mesh micro-grid (tiny dark pores like real Nike/Adidas training pinnies)
          const float mx_g = std::sin(U * 3.1f) * std::sin(V * 3.1f);
          const float pore = (mx_g > 0.42f) ? 0.80f : 1.0f;
          if (trim) {
            c[0] = 32.f;
            c[1] = 34.f;
            c[2] = 40.f;
          } else {
            // Vivid fluorescent orange training bib with underlying kit fold shading intact
            c[0] = 255.f * pore;
            c[1] = 104.f * pore;
            c[2] = 14.f * pore;
          }
        }
      }
      // 2027.57.2: the collar goes all the way round, also where the club's drawing has its neck hole.
      if (plain && (c[3] >= 128 || (map.detail[i] & 1)) && !(wearBib && mapV / 64.f < 408.f && mapU / 64.f > 95.f && mapU / 64.f < 930.f)) {
        const Uint8 d = map.detail[i];
        const float U = mapU / 64.f, V = mapV / 64.f;
        if (d & (1 | 2 | 8 | 16 | 32)) {
          c[0] = accent.coords[0];
          c[1] = accent.coords[1];
          c[2] = accent.coords[2];
        } else {
          if (d & 4)
            shade *= .86f;
          if (V < 412) {  // the shirt's tonal weave
            // 2027.22: half as strong - the thin pinstripes shimmered at match distance.
            // 2027.30: the hoop (1) and diagonal block (2) weaves were cut by the UV islands into
            // pale rectangles on the back that read as a ghost number; now pinstripe or gradient.
            const float m = weave == 0   ? (std::fmod(U, 17.f) < 1.7f ? .97f : 1.f)
                                         : 1.f - .06f * std::clamp((V - 180.f) / 232.f, 0.f, 1.f);
            shade *= m;
          }
        }
      }
      sdl_putpixel(out, x, y,
                   SDL_MapRGBA(out->format, Uint8(std::clamp(c[0] * shade, 0.f, 255.f)),
                               Uint8(std::clamp(c[1] * shade, 0.f, 255.f)),
                               Uint8(std::clamp(c[2] * shade, 0.f, 255.f)), 255));
    }
  return out;
}
// The number atlas in the team's colours: dark digits on light shirts, white ones with a dark
// edge on dark or saturated shirts (sampled where the number sits: the middle of the back).
boost::intrusive_ptr<Resource<Surface>> TeamNumbers(SDL_Surface* kit, const Vector3& tint,
                                                    const std::string& kitName) {
  auto manager = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface);
  bool exists = false;
  auto out = manager->Fetch("ufg_numbers__team_" + kitName, false, exists, true);
  if (exists)
    return out;
  Vector3 back(0);
  int n = 0;
  for (int y = 170; y < 330; y += 8)
    for (int x = 700; x < 840; x += 8) {
      Uint8 r, g, b, a;
      SDL_GetRGBA(sdl_getpixel(kit, x * kit->w / 1024, y * kit->h / 1024), kit->format, &r, &g, &b, &a);
      if (a < 128)
        continue;
      back += Vector3(r, g, b);
      n++;
    }
  back = n ? back / float(n) : tint;
  const float luma = .2126f * back.coords[0] + .7152f * back.coords[1] + .0722f * back.coords[2];
  const bool light = luma > 145;
  const Vector3 fill = light ? Vector3(16, 20, 34) : Vector3(246, 246, 242);
  const Vector3 edge = light ? back * .82f : back * .30f;
  auto atlas = manager->Fetch("media/objects/players/donor/ufg_numbers.png", true, true);
  SDL_Surface* input = atlas->GetResource()->GetData();
  SDL_Surface* result = CreateSDLSurface(input->w, input->h);
  for (int y = 0; y < input->h; y++)
    for (int x = 0; x < input->w; x++) {
      Uint8 f, o, unused, a;
      SDL_GetRGBA(sdl_getpixel(input, x, y), input->format, &f, &o, &unused, &a);
      const float k = (f + 1.f) / (f + o + 2.f);
      const Vector3 c = fill * k + edge * (1 - k);
      sdl_putpixel(result, x, y,
                   SDL_MapRGBA(result->format, Uint8(c.coords[0]), Uint8(c.coords[1]),
                               Uint8(c.coords[2]), a));
    }
  out->GetResource()->SetData(result);
  return out;
}
}  // namespace
void ApplyDonorKit(std::vector<MaterializedTriangleMesh>& parts,
                   boost::intrusive_ptr<Resource<Surface>> kit, bool wearBib) {
  if (!kit || !kit->GetResource()->GetData())
    return;
  SDL_Surface* source = kit->GetResource()->GetData();
  // Read the actual club kit, not a hard-coded home/away colour. Quantized
  // dominant fabric colour ignores transparent template margins and logos.
  std::map<unsigned, std::pair<int, Vector3>> histogram;
  for (int y = 0; y < source->h / 2; y += std::max(1, source->h / 40))
    for (int x = 0; x < source->w; x += std::max(1, source->w / 48)) {
      Uint8 r, g, b, a;
      SDL_GetRGBA(sdl_getpixel(source, x, y), source->format, &r, &g, &b, &a);
      if (a < 128)
        continue;
      const unsigned key = (r / 32) * 64 + (g / 32) * 8 + b / 32;
      auto& bin = histogram[key];
      ++bin.first;
      bin.second += Vector3(r, g, b);
    }
  Vector3 tint(240, 240, 240);
  int dominant = 0;
  for (const auto& b : histogram)
    if (b.second.first > dominant) {
      dominant = b.second.first;
      tint = b.second.second / float(dominant);
    }
  auto manager = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface);
  for (auto& part : parts) {
    auto base = part.material.diffuseTexture;
    if (!base)
      continue;
    const auto name = base->GetIdentString();
    // Preserve the neutral source key across subsequent kit changes.
    const auto marker = name.find("__team_");
    const auto originalName = name.substr(0, marker);
    // 2027.21: a club-atlas garment with a kit map gets the same trims, weave and knit as every
    // other player's kit (it wore the bare club image: a plain club looked like flat paint).
    if (DonorUsesClubAtlas(originalName) && !LoadKitMap(originalName)) {
      part.material.diffuseTexture = kit;
      continue;
    }
    if (name.find("ufg_numbers") != std::string::npos) {
      part.material.diffuseTexture = TeamNumbers(source, tint, kit->GetIdentString());
      continue;
    }
    if (name.find("donor_") != 0 || (name.find("_kit_") == std::string::npos &&
                                     !DonorUsesClubAtlas(originalName)))
      continue;
    if (marker != std::string::npos)
      base = manager->Fetch("media/objects/players/donor/" + originalName, true, true);
    bool exists = false;
    const std::string cacheSuffix = wearBib ? "__bib" : "";
    auto tinted =
        manager->Fetch(originalName + "__team_" + kit->GetIdentString() + cacheSuffix, false, exists, true);
    if (!exists) {
      SDL_Surface* input = base->GetResource()->GetData();
      if (const KitMap* map = LoadKitMap(originalName)) {
        const auto began = std::chrono::steady_clock::now();
        tinted->GetResource()->SetData(MappedKit(*map, input, source, tint,
                                                 unsigned(std::hash<std::string>()(kit->GetIdentString())),
                                                 wearBib));
        Log(e_Notice, "DonorPlayers", "Kit",
            originalName + " for " + kit->GetIdentString() + ": " +
                std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::steady_clock::now() - began).count()) + " ms");
        part.material.diffuseTexture = tinted;
        part.material.specular_amount = .012f;  // a faint polyester sheen on the folds
        part.material.shininess = .06f;
        continue;
      }
      SDL_Surface* out = CreateSDLSurface(input->w, input->h);
      for (int y = 0; y < input->h; y++)
        for (int x = 0; x < input->w; x++) {
          Uint8 r, g, b, a;
          SDL_GetRGBA(sdl_getpixel(input, x, y), input->format, &r, &g, &b, &a);
          const float fabric = DonorFabricResponse(r, g, b);
          const float rr = (wearBib && y < input->h / 2) ? 255.f : tint.coords[0];
          const float gg = (wearBib && y < input->h / 2) ? 104.f : tint.coords[1];
          const float bb = (wearBib && y < input->h / 2) ? 14.f  : tint.coords[2];
          sdl_putpixel(
              out, x, y,
              SDL_MapRGBA(out->format, Uint8(rr * fabric),
                          Uint8(gg * fabric), Uint8(bb * fabric), a));
        }
      tinted->GetResource()->SetData(out);
    }
    part.material.diffuseTexture = tinted;
    if (LoadKitMap(originalName)) {  // every player on a mapped kit, not only the first
      part.material.specular_amount = .012f;
      part.material.shininess = .06f;
    }
  }
}
}
