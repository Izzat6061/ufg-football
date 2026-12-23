// UFG_MODIFIED_NOTICE: Generated squads for clubs without a licensed roster, 2026-12-02.
#include "generatedclubs.hpp"
#include "main.hpp"
#include "utils.hpp"
#include "base/utils.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace ufg {
namespace {
constexpr int kRevision = 202702;  // 202702: Eredivisie, Saudi, MLS, Liga MX, Argentina, Brazil
std::string Quote(const std::string& value) {
  std::string s = "'";
  for (char c : value) {
    s += c;
    if (c == '\'')
      s += '\'';
  }
  return s + "'";
}
// Small deterministic generator: the same club always gets the same squad.
struct Rng {
  std::uint32_t state;
  explicit Rng(const std::string& seed) : state(2166136261u) {
    for (unsigned char c : seed)
      state = (state ^ c) * 16777619u;
    if (!state)
      state = 1;
  }
  std::uint32_t Next() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
  }
  int Range(int lo, int hi) { return lo + int(Next() % unsigned(hi - lo + 1)); }
};
struct NamePool {
  std::vector<const char*> first, last;
};
const NamePool& Pool(int country) {
  static const std::array<NamePool, 17> pools = {{
      {{"James", "Harry", "Jack", "Oliver", "Charlie", "George", "Callum", "Lewis", "Ryan",
        "Ben", "Josh", "Kieran", "Tom", "Sam", "Jordan", "Luke", "Danny", "Connor", "Mason",
        "Reece", "Jamie", "Liam", "Alfie", "Owen"},
       {"Walker", "Thompson", "Clarke", "Hughes", "Wright", "Robinson", "Evans", "Wood",
        "Turner", "Hill", "Cooper", "Ward", "Morris", "Bennett", "Barnes", "Fletcher", "Dawson",
        "Palmer", "Harrison", "Shaw", "Chambers", "Holmes", "Webb", "Pearce", "Doyle", "Lowe",
        "Kelly", "Burke", "Marsh", "Taylor"}},
      {{"Lukas", "Leon", "Jonas", "Felix", "Niklas", "Tim", "Max", "Jan", "Florian", "Kevin",
        "Marco", "Julian", "Moritz", "Paul", "Tobias", "Fabian", "Dennis", "Robin", "Philipp",
        "Nico", "Kai", "Lars", "Timo", "Erik"},
       {"Müller", "Schmidt", "Weber", "Wagner", "Becker", "Hoffmann", "Schulz", "Koch",
        "Richter", "Klein", "Wolf", "Neumann", "Schwarz", "Zimmermann", "Braun", "Krüger",
        "Hartmann", "Lange", "Werner", "Krause", "Meier", "Lehmann", "Kaiser", "Fuchs",
        "Vogel", "Engel", "Brandt", "Hahn", "Pohl", "Arnold"}},
      {{"Pablo", "Sergio", "Álvaro", "Javier", "Raúl", "Daniel", "Adrián", "Iker", "Unai",
        "Diego", "Rubén", "Carlos", "Mario", "Hugo", "Iván", "Marc", "Óscar", "Alberto", "Jorge",
        "Víctor", "Aitor", "Borja", "Nacho", "Jon"},
       {"García", "Martínez", "López", "Sánchez", "Pérez", "Gómez", "Fernández", "Ruiz",
        "Díaz", "Moreno", "Muñoz", "Romero", "Navarro", "Torres", "Domínguez", "Vázquez", "Gil",
        "Serrano", "Ramos", "Blanco", "Molina", "Castro", "Ortega", "Delgado", "Marín", "Rubio",
        "Iglesias", "Medina", "Cano", "Prieto"}},
      {{"Lucas", "Hugo", "Théo", "Maxime", "Antoine", "Clément", "Mathis", "Enzo", "Louis",
        "Nathan", "Thomas", "Bastien", "Quentin", "Romain", "Julien", "Florian", "Kylian",
        "Yanis", "Adrien", "Benjamin", "Corentin", "Rayan", "Malo", "Baptiste"},
       {"Martin", "Bernard", "Dubois", "Durand", "Lefebvre", "Moreau", "Laurent", "Simon",
        "Michel", "Leroy", "Roux", "David", "Bertrand", "Morel", "Fournier", "Girard",
        "Bonnet", "Dupont", "Lambert", "Fontaine", "Rousseau", "Vincent", "Muller", "Faure",
        "Mercier", "Blanc", "Guerin", "Boyer", "Garnier", "Chevalier"}},
      {{"Lorenzo", "Matteo", "Andrea", "Alessandro", "Davide", "Federico", "Riccardo",
        "Simone", "Marco", "Luca", "Giacomo", "Tommaso", "Nicolò", "Gianluca", "Filippo",
        "Pietro", "Stefano", "Daniele", "Edoardo", "Gabriele", "Manuel", "Samuele", "Mattia",
        "Emanuele"},
       {"Rossi", "Russo", "Ferrari", "Esposito", "Bianchi", "Romano", "Colombo", "Ricci",
        "Marino", "Greco", "Bruno", "Gallo", "Conti", "De Luca", "Mancini", "Costa", "Giordano",
        "Rizzo", "Lombardi", "Moretti", "Barbieri", "Fontana", "Santoro", "Mariani", "Rinaldi",
        "Caruso", "Ferrara", "Galli", "Martini", "Leone"}},
      // International players found in every European squad.
      {{"Gabriel", "Mateus", "Thiago", "Moussa", "Ibrahima", "Youssef", "Kwame", "Samuel",
        "Emmanuel", "Lucas", "Joao", "Rafael", "Mohamed", "Cheick", "Victor", "Ivan", "Luka",
        "Nikola", "Andrei", "Kenji", "Takumi", "Oscar", "Erling", "Mikkel"},
       {"Silva", "Santos", "Oliveira", "Diallo", "Traoré", "Koné", "Mensah", "Boateng",
        "Okafor", "Haddad", "Benali", "Petrović", "Jovanović", "Novak", "Kovač", "Popescu",
        "Nakamura", "Tanaka", "Andersen", "Nielsen", "Larsen", "Costa", "Pereira", "Camara",
        "Sow", "Mendes", "Ferreira", "Horvat", "Berisha", "Yilmaz"}},
      // 6: Netherlands
      {{"Daan", "Sem", "Luuk", "Milan", "Jesse", "Bram", "Thijs", "Stijn", "Jens", "Ruben",
        "Joey", "Kees", "Wout", "Teun", "Niels", "Koen", "Mats", "Jurrien", "Davy", "Bart"},
       {"de Jong", "Jansen", "de Vries", "van den Berg", "Bakker", "Visser", "Smit", "Meijer",
        "de Boer", "Mulder", "Bos", "Vos", "Peters", "Hendriks", "van Dijk", "Dekker", "Brouwer",
        "de Wit", "Dijkstra", "Kok", "Veenstra", "Kramer", "van Leeuwen", "Hoekstra"}},
      // 7: Saudi Arabia
      {{"Salem", "Fahad", "Abdullah", "Mohammed", "Saud", "Nawaf", "Yasser", "Faisal", "Sultan",
        "Turki", "Hattan", "Abdulrahman", "Ali", "Khalid", "Saleh", "Firas", "Ayman", "Nasser"},
       {"Al-Dawsari", "Al-Shahrani", "Al-Faraj", "Al-Bulaihi", "Al-Ghannam", "Al-Malki",
        "Al-Owais", "Al-Shehri", "Al-Buraikan", "Kanno", "Al-Amri", "Al-Tambakti", "Al-Juwayr",
        "Al-Harbi", "Al-Qahtani", "Al-Mutairi", "Al-Otaibi", "Al-Zahrani", "Al-Najei"}},
      // 8: Brazil
      {{"Gabriel", "Lucas", "Matheus", "Pedro", "João", "Vitor", "Rafael", "Bruno", "Thiago",
        "Felipe", "Gustavo", "Caio", "Igor", "Arthur", "Renan", "Wesley", "Everton", "Danilo"},
       {"Silva", "Santos", "Oliveira", "Souza", "Lima", "Pereira", "Costa", "Rodrigues", "Almeida",
        "Nascimento", "Carvalho", "Gomes", "Ribeiro", "Martins", "Rocha", "Barbosa", "Araújo",
        "Moura", "Teixeira", "Cardoso", "Freitas", "Monteiro"}},
      // 9-16 (2027.51): national-team pools. Common given names and surnames only.
      // 9: Uzbekistan
      {{"Aziz", "Jasur", "Sardor", "Otabek", "Bekzod", "Sherzod", "Dilshod", "Javohir", "Rustam",
        "Timur", "Ulugbek", "Farrukh", "Islom", "Jamshid", "Akmal", "Bobur", "Doston", "Abbos",
        "Nodir", "Shohruh"},
       {"Karimov", "Rakhimov", "Yusupov", "Tursunov", "Alimov", "Ergashev", "Nazarov", "Sobirov",
        "Kholmatov", "Usmonov", "Abdullaev", "Mirzaev", "Ismoilov", "Saidov", "Juraev", "Qodirov",
        "Haydarov", "Normatov", "Rashidov", "Azimov", "Valiev", "Toshpulatov"}},
      // 10: Kazakhstan
      {{"Nurlan", "Yerlan", "Askhat", "Dauren", "Bauyrzhan", "Arman", "Islam", "Ruslan", "Azamat",
        "Timur", "Samat", "Nurbol", "Yerkebulan", "Daniyar", "Alibek", "Maksat"},
       {"Nurlanov", "Abenov", "Serikbaev", "Zhaksylykov", "Kenzhebekov", "Tolegenov", "Bekov",
        "Akhmetov", "Iskakov", "Omarov", "Sadykov", "Sultanov", "Zhumabaev", "Baimukhamedov",
        "Dzhakupov", "Utegenov", "Ermekov", "Kassymov", "Tulegenov", "Amanov"}},
      // 11: Japan
      {{"Haruto", "Ren", "Yuto", "Sota", "Kaito", "Riku", "Hayato", "Takumi", "Daiki", "Shota",
        "Kenta", "Yuki", "Ryo", "Kazuki", "Taiga", "Sho", "Koki", "Naoki"},
       {"Sato", "Suzuki", "Takahashi", "Watanabe", "Ito", "Yamamoto", "Nakamura", "Kobayashi",
        "Kato", "Yoshida", "Yamada", "Sasaki", "Matsumoto", "Inoue", "Kimura", "Hayashi",
        "Shimizu", "Mori", "Ikeda", "Hashimoto", "Ishikawa", "Ogawa"}},
      // 12: Korea
      {{"Min-jun", "Seo-jun", "Ji-ho", "Hyun-woo", "Jun-young", "Dong-hyun", "Sung-min",
        "Jae-won", "Tae-yang", "Woo-jin", "Ji-hoon", "Sang-ho", "Kyung-soo", "Do-yoon",
        "Young-jae", "Seung-hyun"},
       {"Kim", "Lee", "Park", "Choi", "Jung", "Kang", "Cho", "Yoon", "Jang", "Lim", "Han", "Oh",
        "Seo", "Shin", "Kwon", "Hwang", "Ahn", "Song", "Yoo", "Hong"}},
      // 13: Iran
      {{"Ali", "Reza", "Mehdi", "Hossein", "Amir", "Mohammad", "Saeed", "Milad", "Arash", "Omid",
        "Hamid", "Kaveh", "Farzad", "Payam", "Majid", "Vahid", "Ehsan", "Behnam"},
       {"Ahmadi", "Hosseini", "Rezaei", "Mohammadi", "Karimi", "Rahimi", "Moradi", "Jafari",
        "Ghasemi", "Sadeghi", "Nouri", "Hashemi", "Kazemi", "Ebrahimi", "Mousavi", "Abbasi",
        "Rostami", "Shirazi", "Tavakoli", "Bagheri"}},
      // 14: Morocco
      {{"Youssef", "Hamza", "Anass", "Mehdi", "Ayoub", "Oussama", "Ilyas", "Soufiane", "Zakaria",
        "Bilal", "Ismael", "Amine", "Adam", "Walid", "Nabil", "Yassine", "Karim", "Tarik"},
       {"El Idrissi", "Benali", "Amrani", "Alaoui", "Bennani", "Tazi", "Chraibi", "El Fassi",
        "Berrada", "Lahlou", "Ouazzani", "Benjelloun", "El Khatib", "Sabri", "Haddadi", "Belkadi",
        "Zerouali", "Naciri", "Bouzid", "Lamrani"}},
      // 15: Argentina
      {{"Facundo", "Matías", "Nicolás", "Agustín", "Tomás", "Joaquín", "Santiago", "Franco",
        "Gonzalo", "Ezequiel", "Leandro", "Federico", "Maximiliano", "Ignacio", "Rodrigo",
        "Bautista", "Valentín", "Ramiro"},
       {"González", "Rodríguez", "Gómez", "Fernández", "López", "Pereyra", "Sosa", "Acosta",
        "Benítez", "Medina", "Herrera", "Suárez", "Aguirre", "Giménez", "Molina", "Castro",
        "Ortiz", "Ledesma", "Ríos", "Ojeda", "Vera", "Funes"}},
      // 16: Portugal
      {{"Diogo", "Tiago", "Gonçalo", "Rafael", "André", "Nuno", "Ricardo", "Rui", "Hugo",
        "Miguel", "Pedro", "Vasco", "Duarte", "Francisco", "Tomás", "Martim", "Henrique",
        "Afonso"},
       {"Santos", "Ferreira", "Pereira", "Oliveira", "Rodrigues", "Martins", "Sousa", "Gomes",
        "Lopes", "Marques", "Alves", "Almeida", "Ribeiro", "Pinto", "Carvalho", "Teixeira",
        "Moreira", "Correia", "Nunes", "Vieira", "Antunes", "Barros"}},
  }};
  return pools[std::min<size_t>(size_t(std::max(country, 0)), pools.size() - 1)];
}
int CountryForLeague(int league) {
  switch (league) {
    case 1:
    case 14:
      return 0;
    case 2:
    case 15:
      return 1;
    case 4:
    case 16:
      return 2;
    case 5:
    case 13:
      return 3;
    case 9:
    case 17:
      return 4;
    case 3:
      return 6;
    case 6:
      return 7;
    case 7:
      return 0;
    case 10:
    case 11:
      return 2;
    case 12:
      return 8;
    default:
      return 5;
  }
}
// Squad layout matching the 4-1-2-3 slot roles used by every club formation:
// GK RB CB CB LB DM CM AM RM CF LM, then seven substitutes.
constexpr std::array<const char*, 18> kRoles = {"GK", "RB", "CB", "CB", "LB", "DM",
                                                "CM", "AM", "RM", "CF", "LM", "GK",
                                                "CB", "RB", "CM", "CM", "LM", "CF"};
enum Group { Keeper, Centre, Full, Middle, Wide, Forward };
Group GroupOf(const std::string& role) {
  if (role == "GK")
    return Keeper;
  if (role == "CB")
    return Centre;
  if (role == "LB" || role == "RB")
    return Full;
  if (role == "DM" || role == "CM")
    return Middle;
  if (role == "CF")
    return Forward;
  return Wide;
}
// Per-role attribute shape (points around the overall rating), in the profile
// order: balance reaction acceleration velocity stamina agility shotpower
// standing sliding control dribble shortpass highpass header shot volley
// calmness workrate resilience defpos offpos vision.
constexpr int kShape[6][22] = {
    {0, 8, -15, -15, -10, 0, -10, -25, -25, -15, -25, -12, -8, -20, -30, -30, 5, -5, 5, 5, -30,
     -10},
    {5, 0, -5, -3, 0, -5, 0, 8, 6, -6, -12, -3, -2, 8, -18, -18, 0, 0, 3, 10, -18, -8},
    {0, 0, 5, 6, 5, 3, -5, 3, 2, -2, 0, -1, 2, -4, -12, -12, -3, 4, 0, 4, -4, -4},
    {0, 0, -2, -3, 5, 0, 0, -3, -5, 3, 1, 6, 4, -6, -4, -6, 3, 5, 0, 0, 0, 6},
    {-3, 2, 4, 3, 0, 6, 0, -15, -18, 6, 7, 4, 2, -8, 2, 0, 2, 0, 0, -12, 6, 6},
    {3, 3, 3, 3, -2, 2, 6, -20, -22, 3, 2, -4, -8, 5, 8, 5, 4, -3, 0, -18, 10, -2},
};
std::string Profile(Group group, int rating, int age, Rng& rng) {
  static const char* keys[] = {"physical_balance",
                               "physical_reaction",
                               "physical_acceleration",
                               "physical_velocity",
                               "physical_stamina",
                               "physical_agility",
                               "physical_shotpower",
                               "technical_standingtackle",
                               "technical_slidingtackle",
                               "technical_ballcontrol",
                               "technical_dribble",
                               "technical_shortpass",
                               "technical_highpass",
                               "technical_header",
                               "technical_shot",
                               "technical_volley",
                               "mental_calmness",
                               "mental_workrate",
                               "mental_resilience",
                               "mental_defensivepositioning",
                               "mental_offensivepositioning",
                               "mental_vision"};
  // Same normalisation as the licensed catalogue (see donorcatalog.cpp) so a
  // generated 70 plays like a catalogue 70.
  const float scale =
      4 * CalculateStat(rating / 100.f, .25f, float(age), e_DevelopmentCurveType_Normal);
  std::string xml;
  for (int i = 0; i < 22; i++) {
    const int value = std::clamp(rating + kShape[group][i] + rng.Range(-4, 4), 25, 95);
    xml += "<" + std::string(keys[i]) + ">" + std::to_string((value / 100.f) / scale) + "</" +
           keys[i] + ">";
  }
  return xml;
}
}  // namespace
std::vector<GeneratedClub> ParseGeneratedClubs(const std::string& text) {
  std::vector<GeneratedClub> clubs;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    if (line.empty())
      continue;
    std::vector<std::string> f;
    size_t start = 0;
    for (size_t i = 0; i <= line.size(); i++)
      if (i == line.size() || line[i] == '\t') {
        f.push_back(line.substr(start, i - start));
        start = i + 1;
      }
    if (f.size() != 7)
      throw std::runtime_error("Invalid generated club columns");
    GeneratedClub c{f[0], f[2], f[3], f[4], f[5], std::stoi(f[1]), std::stoi(f[6])};
    if (c.code.empty() || c.name.empty() || c.league <= 0 || c.rating < 40 || c.rating > 95)
      throw std::runtime_error("Invalid generated club " + c.code);
    clubs.push_back(std::move(c));
  }
  return clubs;
}
namespace {
std::vector<GeneratedPlayer> Squad(const GeneratedClub& club, int country, int ownShare,
                                   int skinLo, int skinHi);
}
std::vector<GeneratedPlayer> GenerateSquad(const GeneratedClub& club) {
  return Squad(club, CountryForLeague(club.league), 72, 1, 4);
}
namespace {
std::vector<GeneratedPlayer> Squad(const GeneratedClub& club, int country, int ownShare,
                                   int skinLo, int skinHi) {
  Rng rng("UFG:" + club.code);
  std::vector<GeneratedPlayer> squad;
  std::vector<std::string> used;
  for (size_t slot = 0; slot < kRoles.size(); slot++) {
    GeneratedPlayer p;
    p.role = kRoles[slot];
    p.slot = int(slot);
    const bool starter = slot < 11;
    p.rating = std::clamp(club.rating + (starter ? rng.Range(-3, 4) : rng.Range(-7, 0)), 45, 92);
    p.age = rng.Range(19, 34);
    const auto& pool = Pool(rng.Range(0, 99) < ownShare ? country : 5);
    do {
      p.lastName = pool.last[rng.Next() % pool.last.size()];
      p.firstName = pool.first[rng.Next() % pool.first.size()];
    } while (std::find(used.begin(), used.end(), p.lastName) != used.end() &&
             used.size() < pool.last.size());
    used.push_back(p.lastName);
    const Group g = GroupOf(p.role);
    p.height = (g == Keeper ? 1.88f : g == Centre ? 1.87f : g == Forward ? 1.83f : 1.78f) +
               rng.Range(-6, 6) / 100.f;
    p.weight = int(p.height * 100 - 105 + rng.Range(-4, 6));
    p.profile = Profile(g, p.rating, p.age, rng);
    p.skin = rng.Range(skinLo, skinHi);
    static const char* hair[] = {"short01", "short02", "medium01", "medium02", "bald"};
    static const char* tint[] = {"black", "darkblonde", "blonde", "black"};
    p.hairStyle = hair[rng.Next() % 5];
    p.hairColour = tint[rng.Next() % 4];
    squad.push_back(std::move(p));
  }
  return squad;
}
}  // namespace
std::string CareerProfileXml(const int a[6], int overall, int age,
                             const std::function<int(const std::string&)>& extra) {
  // Engine profile order (see Profile()); each value comes from one career attribute.
  static const char* keys[] = {"physical_balance", "physical_reaction", "physical_acceleration",
                               "physical_velocity", "physical_stamina", "physical_agility",
                               "physical_shotpower", "technical_standingtackle",
                               "technical_slidingtackle", "technical_ballcontrol",
                               "technical_dribble", "technical_shortpass", "technical_highpass",
                               "technical_header", "technical_shot", "technical_volley",
                               "mental_calmness", "mental_workrate", "mental_resilience",
                               "mental_defensivepositioning", "mental_offensivepositioning",
                               "mental_vision"};
  // -1 = overall; otherwise index into pace, shooting, passing, dribbling, defending, physical.
  static const int source[22] = {5, -1, 0, 0, 5, 3, 1, 4, 4, 3, 3, 2, 2, 5, 1, 1, -1, 5, 5, 4, 1, 2};
  const float scale =
      4 * CalculateStat(overall / 100.f, .25f, float(age), e_DevelopmentCurveType_Normal);
  std::string xml;
  for (int i = 0; i < 22; i++) {
    const int value = std::clamp((source[i] < 0 ? overall : a[source[i]]) + (extra ? extra(keys[i]) : 0), 20, 99);
    xml += "<" + std::string(keys[i]) + ">" + std::to_string((value / 100.f) / scale) + "</" +
           keys[i] + ">";
  }
  return xml;
}
int CreateCareerPlayer(int club, const std::string& name, const std::string& role,
                       const int attributes[6], int overall, int age) {
  auto* db = GetDB();
  if (!db || club <= 0)
    return 0;
  std::string first = name, last = name;
  const auto space = name.find(' ');
  if (space != std::string::npos) {
    first = name.substr(0, space);
    last = name.substr(space + 1);
  } else
    first.clear();
  auto r = db->Query("SELECT COALESCE(MAX(id),0)+1 FROM players");
  const int id = r->data.empty() ? 0 : std::stoi(r->data[0][0]);
  if (id <= 0)
    return 0;
  const bool ok = db->Execute(
      "INSERT INTO players(id,team_id,nationalteam_id,firstname,lastname,role,age,base_stat,profile_xml,skincolor,hairstyle,haircolor,height,weight,formationorder,nationalteamformationorder) VALUES(" +
      std::to_string(id) + "," + std::to_string(club) + ",-1," + Quote(first) + "," + Quote(last) +
      "," + Quote(role) + "," + std::to_string(age) + "," + std::to_string(overall / 100.f) + "," +
      Quote(CareerProfileXml(attributes, overall, age)) + ",2,'short01','black',1.80,75,90,-1)");
  return ok ? id : 0;
}
bool UpdateCareerPlayer(int id, int club, const int attributes[6], int overall, int age,
                        const std::function<int(const std::string&)>& extra) {
  auto* db = GetDB();
  return db && id > 0 &&
         db->Execute("UPDATE players SET team_id=" + std::to_string(club) +
                     ",age=" + std::to_string(age) + ",base_stat=" + std::to_string(overall / 100.f) +
                     ",profile_xml=" + Quote(CareerProfileXml(attributes, overall, age, extra)) +
                     " WHERE id=" + std::to_string(id));
}
bool EnsureGeneratedClubs() {
  static bool ready = false;
  if (ready)
    return true;
  auto* db = GetDB();
  if (!db)
    return false;
  try {
    const auto clubs =
        ParseGeneratedClubs(blunted::file_to_string("media/donor/generated_clubs.tsv"));
    auto exec = [&](const std::string& sql) {
      if (!db->Execute(sql))
        throw std::runtime_error("Generated club transaction failed");
    };
    auto scalar = [&](const std::string& sql) {
      auto r = db->Query(sql);
      return r->data.empty() || r->data[0].empty() ? 0 : std::atoi(r->data[0][0].c_str());
    };
    exec(
        "CREATE TABLE IF NOT EXISTS ufg_catalogue_state(key TEXT PRIMARY KEY,revision INTEGER NOT NULL)");
    if (scalar("SELECT revision FROM ufg_catalogue_state WHERE key='generated'") >= kRevision) {
      ready = true;
      return true;
    }
    exec("BEGIN IMMEDIATE");
    exec(
        "CREATE TABLE IF NOT EXISTS ufg_club_bindings(source_id TEXT PRIMARY KEY,team_id INTEGER NOT NULL UNIQUE)");
    // Any club with a licensed formation is a valid template for the tactics.
    const int templateTeam = scalar(
        "SELECT team_id FROM ufg_club_bindings WHERE source_id='RMA' UNION ALL SELECT MIN(id) FROM teams LIMIT 1");
    for (const auto& c : clubs) {
      const std::string source = "GEN_" + c.code;
      int id = scalar("SELECT team_id FROM ufg_club_bindings WHERE source_id=" + Quote(source));
      if (id) {
        // Keep the user's transfers: only refresh the club's identity.
        exec("UPDATE teams SET name=" + Quote(c.name) + ",shortname=" + Quote(c.shortName) +
             ",color1=" + Quote(c.colour1) + ",color2=" + Quote(c.colour2) +
             " WHERE id=" + std::to_string(id));
        continue;
      }
      id = scalar("SELECT COALESCE(MAX(id),0)+1 FROM teams");
      exec(
          "INSERT INTO teams(id,league_id,name,logo_url,kit_url,formation_xml,formation_factory_xml,tactics_xml,tactics_factory_xml,shortname,color1,color2) SELECT " +
          std::to_string(id) + "," + std::to_string(c.league) + "," + Quote(c.name) +
          ",'','',formation_factory_xml,formation_factory_xml,tactics_factory_xml,tactics_factory_xml," +
          Quote(c.shortName) + "," + Quote(c.colour1) + "," + Quote(c.colour2) +
          " FROM teams WHERE id=" + std::to_string(templateTeam));
      if (!scalar("SELECT COUNT(*) FROM teams WHERE id=" + std::to_string(id)))
        throw std::runtime_error("No template club");
      exec("INSERT INTO ufg_club_bindings VALUES(" + Quote(source) + "," + std::to_string(id) +
           ")");
      int next = scalar("SELECT COALESCE(MAX(id),0)+1 FROM players");
      for (const auto& p : GenerateSquad(c))
        exec(
            "INSERT INTO players(id,team_id,nationalteam_id,firstname,lastname,role,age,base_stat,profile_xml,skincolor,hairstyle,haircolor,height,weight,formationorder,nationalteamformationorder) VALUES(" +
            std::to_string(next++) + "," + std::to_string(id) + ",-1," + Quote(p.firstName) +
            "," + Quote(p.lastName) + "," + Quote(p.role) + "," + std::to_string(p.age) + "," +
            std::to_string(p.rating / 100.f) + "," + Quote(p.profile) + "," +
            std::to_string(p.skin) + "," + Quote(p.hairStyle) + "," + Quote(p.hairColour) + "," +
            std::to_string(p.height) + "," + std::to_string(p.weight) + "," +
            std::to_string(p.slot) + ",-1)");
    }
    exec("INSERT OR REPLACE INTO ufg_catalogue_state VALUES('generated'," +
         std::to_string(kRevision) + ")");
    exec("COMMIT");
    ready = true;
    return true;
  } catch (const std::exception& e) {
    db->Execute("ROLLBACK");
    blunted::Log(blunted::e_Error, "GeneratedClubs", "Migration", e.what());
    return false;
  }
}
// 2027.51: national teams for the "Кубок Наций UFG". Crests are UFG shields built around
// public-domain flags (see licenses/THIRD_PARTY_ASSETS.md); no federation marks are used.
namespace {
struct Nation {
  const char *code, *name, *colour1, *colour2;
  int rating, pool, ownShare, skinLo, skinHi;
};
constexpr int kNationsRevision = 202751;
constexpr Nation kNations[] = {
    {"UZB", "Узбекистан", "22,110,190", "255,255,255", 72, 9, 100, 1, 2},
    {"KAZ", "Казахстан", "0,175,202", "254,197,0", 66, 10, 100, 1, 2},
    {"JPN", "Япония", "0,40,120", "255,255,255", 79, 11, 100, 1, 2},
    {"KOR", "Южная Корея", "200,16,46", "20,20,30", 77, 12, 100, 1, 2},
    {"IRN", "Иран", "255,255,255", "218,0,0", 75, 13, 100, 1, 3},
    {"KSA", "Саудовская Аравия", "0,108,53", "255,255,255", 72, 7, 100, 2, 3},
    {"BRA", "Бразилия", "254,221,0", "0,96,170", 85, 8, 100, 1, 4},
    {"ARG", "Аргентина", "117,170,219", "255,255,255", 86, 15, 100, 1, 2},
    {"FRA", "Франция", "0,35,149", "255,255,255", 87, 3, 80, 1, 4},
    {"GER", "Германия", "255,255,255", "20,20,20", 84, 1, 90, 1, 3},
    {"ESP", "Испания", "198,11,30", "255,196,0", 87, 2, 95, 1, 2},
    {"ENG", "Англия", "255,255,255", "0,36,125", 86, 0, 90, 1, 4},
    {"POR", "Португалия", "160,0,30", "0,102,0", 85, 16, 100, 1, 3},
    {"ITA", "Италия", "0,82,165", "255,255,255", 82, 4, 100, 1, 2},
    {"NED", "Нидерланды", "255,110,0", "0,30,100", 83, 6, 90, 1, 4},
    {"MAR", "Марокко", "193,39,45", "0,98,51", 80, 14, 100, 2, 3},
};
}  // namespace
std::vector<GeneratedPlayer> GenerateNationalSquad(const std::string& code) {
  for (const auto& n : kNations)
    if (code == n.code) {
      GeneratedClub c{std::string("NAT_") + n.code, n.name, n.code, n.colour1, n.colour2,
                      kNationsLeague, n.rating};
      return Squad(c, n.pool, n.ownShare, n.skinLo, n.skinHi);
    }
  return {};
}
int NationalTeamCount() { return int(sizeof kNations / sizeof kNations[0]); }
bool EnsureNationalTeams() {
  static bool ready = false;
  if (ready)
    return true;
  auto* db = GetDB();
  if (!db)
    return false;
  try {
    auto exec = [&](const std::string& sql) {
      if (!db->Execute(sql))
        throw std::runtime_error("National team transaction failed");
    };
    auto scalar = [&](const std::string& sql) {
      auto r = db->Query(sql);
      return r->data.empty() || r->data[0].empty() ? 0 : std::atoi(r->data[0][0].c_str());
    };
    exec(
        "CREATE TABLE IF NOT EXISTS ufg_catalogue_state(key TEXT PRIMARY KEY,revision INTEGER NOT NULL)");
    if (scalar("SELECT revision FROM ufg_catalogue_state WHERE key='nations'") >= kNationsRevision) {
      ready = true;
      return true;
    }
    exec("BEGIN IMMEDIATE");
    exec(
        "CREATE TABLE IF NOT EXISTS ufg_club_bindings(source_id TEXT PRIMARY KEY,team_id INTEGER NOT NULL UNIQUE)");
    exec("INSERT INTO countries(region_id,name) SELECT 1,'International' WHERE NOT EXISTS(SELECT 1 FROM countries WHERE name='International')");
    const int country = scalar("SELECT id FROM countries WHERE name='International' LIMIT 1");
    exec("INSERT OR IGNORE INTO leagues(id,country_id,name,logo_url) VALUES(" +
         std::to_string(kNationsLeague) + "," + std::to_string(country) +
         ",'Сборные','images_competitions/ufg_nations.png')");
    exec("UPDATE leagues SET name='Сборные',logo_url='images_competitions/ufg_nations.png' WHERE id=" +
         std::to_string(kNationsLeague));
    const int templateTeam = scalar(
        "SELECT team_id FROM ufg_club_bindings WHERE source_id='RMA' UNION ALL SELECT MIN(id) FROM teams LIMIT 1");
    for (const auto& n : kNations) {
      const std::string source = std::string("NAT_") + n.code;
      std::string logo = "images_teams/nations/" + std::string(n.code) + ".png";
      for (auto& ch : logo)
        ch = char(std::tolower(static_cast<unsigned char>(ch)));
      int id = scalar("SELECT team_id FROM ufg_club_bindings WHERE source_id=" + Quote(source));
      if (id) {
        exec("UPDATE teams SET name=" + Quote(n.name) + ",shortname=" + Quote(n.code) +
             ",logo_url=" + Quote(logo) + ",league_id=" + std::to_string(kNationsLeague) +
             ",color1=" + Quote(n.colour1) + ",color2=" + Quote(n.colour2) +
             " WHERE id=" + std::to_string(id));
        continue;
      }
      id = scalar("SELECT COALESCE(MAX(id),0)+1 FROM teams");
      exec(
          "INSERT INTO teams(id,league_id,name,logo_url,kit_url,formation_xml,formation_factory_xml,tactics_xml,tactics_factory_xml,shortname,color1,color2) SELECT " +
          std::to_string(id) + "," + std::to_string(kNationsLeague) + "," + Quote(n.name) + "," +
          Quote(logo) +
          ",'',formation_factory_xml,formation_factory_xml,tactics_factory_xml,tactics_factory_xml," +
          Quote(n.code) + "," + Quote(n.colour1) + "," + Quote(n.colour2) +
          " FROM teams WHERE id=" + std::to_string(templateTeam));
      if (!scalar("SELECT COUNT(*) FROM teams WHERE id=" + std::to_string(id)))
        throw std::runtime_error("No template club");
      exec("INSERT INTO ufg_club_bindings VALUES(" + Quote(source) + "," + std::to_string(id) +
           ")");
      int next = scalar("SELECT COALESCE(MAX(id),0)+1 FROM players");
      for (const auto& p : GenerateNationalSquad(n.code))
        exec(
            "INSERT INTO players(id,team_id,nationalteam_id,firstname,lastname,role,age,base_stat,profile_xml,skincolor,hairstyle,haircolor,height,weight,formationorder,nationalteamformationorder) VALUES(" +
            std::to_string(next++) + "," + std::to_string(id) + ",-1," + Quote(p.firstName) +
            "," + Quote(p.lastName) + "," + Quote(p.role) + "," + std::to_string(p.age) + "," +
            std::to_string(p.rating / 100.f) + "," + Quote(p.profile) + "," +
            std::to_string(p.skin) + "," + Quote(p.hairStyle) + "," + Quote(p.hairColour) + "," +
            std::to_string(p.height) + "," + std::to_string(p.weight) + "," +
            std::to_string(p.slot) + ",-1)");
    }
    exec("INSERT OR REPLACE INTO ufg_catalogue_state VALUES('nations'," +
         std::to_string(kNationsRevision) + ")");
    exec("COMMIT");
    ready = true;
    return true;
  } catch (const std::exception& e) {
    db->Execute("ROLLBACK");
    blunted::Log(blunted::e_Error, "NationalTeams", "Migration", e.what());
    return false;
  }
}
}  // namespace ufg
