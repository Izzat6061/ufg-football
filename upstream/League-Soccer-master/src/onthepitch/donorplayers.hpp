// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "data/playerdata.hpp"
#include "scene/objects/geometry.hpp"
#include "donorvisualrig.hpp"
class TeamData;
namespace ufg {
std::string DonorModelFor(const std::string& name);
std::string DonorAvatarFor(const std::string& name);
const DonorVisualRig* DonorRigFor(PlayerData* player);
// shirtNumber: the digits on the model's number layer (0: none, e.g. officials).
bool AttachDonorPlayer(PlayerData* player, int instanceID, blunted::Geometry* geometry,
                       std::map<blunted::Vector3, blunted::Vector3>& colors, int shirtNumber = 0);
// 2027.16: a body by model name (officials have no PlayerData card).
bool AttachDonorModel(const std::string& model, int instanceID, blunted::Geometry* geometry,
                      std::map<blunted::Vector3, blunted::Vector3>& colors, int shirtNumber = 0);
// 2027.18: a stable, unique shirt number per player of a team: the real players' own numbers,
// then by formation role (1 keeper, 2 right back, 3 left back, 4/5 centre backs, 6, 7, 8, 9,
// 10, 11), then 12 upwards (ShirtNumber below).
// Players without their own body share the three squad bodies (2027.46: Marcus, Luka, Amir -
// tools/models/prepare_squad.py; before: football_player / man_player), chosen per
// database ID; Marcus for about one in ten.
std::string GenericDonorModel(int databaseID);
// 2027.46: the referee and the linesmen (by instance ID): Luka or Amir.
std::string OfficialDonorModel(int index);
// Skin tone / hair colour variant for players on the shared generic body (2026.21.11).
// Officials: black boots (2027.18).
void ApplyOfficialLook(std::vector<blunted::MaterializedTriangleMesh>& parts);
void ApplyGenericLook(std::vector<blunted::MaterializedTriangleMesh>& parts, int databaseID);
int ShirtNumber(TeamData* team, int databaseID);
// A fixed number for one player (the career footballer's own number); 0 clears it.
void ShirtNumberOverride(int databaseID, int number);
float DonorBootSoleTiltRad(const std::string& model);
float DonorBootSoleTiltForPlayer(PlayerData* player);
void ApplyDonorKit(std::vector<blunted::MaterializedTriangleMesh>& parts,
                   boost::intrusive_ptr<blunted::Resource<blunted::Surface>> kit,
                   bool wearBib = false);
}
