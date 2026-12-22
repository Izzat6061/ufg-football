// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
// 2027.54: which foot a player kicks with. Every pass used to come off the right foot and every
// shot off the left one: the foot was only whichever clip came first in the alphabet. Well-known
// players have their real foot; the others get one from their database id, with the share of
// left-footers their position has in real squads (most left backs, about a fifth elsewhere).
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
namespace ufg {
inline constexpr const char* LeftFooted[] = {
    "Abner Vinícius", "Adrien Rabiot", "Alexander Sørloth", "Alphonso Davies", "Amad",
    "Andrew Robertson", "Antonee Robinson", "Antony", "Arda Güler", "Arjen Robben",
    "Ayden Heaven", "Aymeric Laporte", "Balde", "Ben Chilwell", "Bernardo Silva", "Bryan Mbeumo",
    "Bukayo Saka", "Caio Henrique", "Calvin Bassey", "Carlos Romero", "Christian Günter",
    "Cole Palmer", "Cucurella", "Daley Blind", "Daniel Svensson", "David Alaba", "David Raum",
    "Dejan Kulusevski", "Destiny Udogie", "Diego León", "Diego Rico", "Eduardo Camavinga",
    "El Hadji Malick Diouf", "Emerson Palmieri", "Endrick", "Erling Haaland", "Estêvão",
    "Fabián Ruiz", "Ferland Mendy", "Filip Kostić", "Fran García", "Fábio Coentrão", "Gabriel",
    "Gareth Bale", "Gayà", "Gerard Martín", "Giovani Lo Celso", "Grimaldo", "Harry Amass",
    "Harvey Elliott", "Ian Maatsen", "Iñigo Martínez", "James Rodríguez", "Jarrad Branthwaite",
    "Javi Galán", "Johan Mojica", "Jordi Alba", "Jorrel Hato", "Joško Gvardiol", "Juan Bernat",
    "Juan Mata", "Kai Havertz", "Kostas Tsimikas", "Lamine Yamal", "Lee Kang In", "Levi Colwill",
    "Lewis Hall", "Lionel Messi", "Lisandro Martínez", "Lucas Digne", "Lucas Hernández",
    "Luke Shaw", "Marcelo", "Marcos Alonso", "Martin Ødegaard", "Matteo Ruggeri",
    "Maxim De Cuyper", "Maximilian Mittelstädt", "Mesut Özil", "Michael Olise",
    "Micky van de Ven", "Miguel Gutiérrez", "Mikel Merino", "Milos Kerkez", "Mohammed Kudus",
    "Myles Lewis-Skelly", "Nico González", "Nico Schlotterbeck", "Nicolás Tagliafico",
    "Noni Madueke", "Nuno Mendes", "Ousmane Dembélé", "Oyarzabal", "Patrick Dorgu", "Pau Torres",
    "Pedro Neto", "Pervis Estupiñán", "Phil Foden", "Piero Hincapié", "Raphinha",
    "Rayan Aït-Nouri", "Rayan Cherki", "Reguilón", "Riccardo Calafiori", "Robin van Persie",
    "Ryan Sessegnon", "Savinho", "Sergi Cardona", "Souza", "Takefusa Kubo", "Ulisses Garcia",
    "Valentín Barco", "Vitaliy Mykolenko", "Yuri Berchiche", "Álvaro Carreras", "Ángel Di María",
};
inline constexpr const char* RightFootedOnTheLeft[] = {
    "Abde", "Alejandro Garnacho", "Alex Iwobi", "Ansu Fati", "Anthony Gordon", "Antonio Nusa",
    "Bradley Barcola", "Cody Gakpo", "Emiliano Buendía", "Ferdi Kadıoğlu", "Gabriel Martinelli",
    "Harvey Barnes", "Ivan Perišić", "Jack Grealish", "Jamie Gittens", "João Cancelo",
    "Jérémy Doku", "Kaoru Mitoma", "Khvicha Kvaratskhelia", "Luis Díaz", "Marcus Rashford",
    "Matheus Cunha", "Mathys Tel", "Moleiro", "Mykhailo Mudryk", "Nico Williams", "Omar Marmoush",
    "Rafael Leão", "Rio Ngumoha", "Rodrygo", "Sadio Mané", "Salem Al Najdi", "Takumi Minamino",
    "Vincenzo Grifo", "Vini Jr.", "Wilson Odobert", "Álex Baena",
};
enum class FootSide { Keeper, LeftBack, LeftWing, RightBack, RightWing, CentreBack, Other };
inline int LeftFootShare(FootSide side) {  // percent
  switch (side) {
    case FootSide::Keeper: return 12;
    case FootSide::LeftBack: return 80;
    case FootSide::LeftWing: return 42;
    case FootSide::RightBack: return 4;
    case FootSide::RightWing: return 26;
    case FootSide::CentreBack: return 24;
    default: return 19;
  }
}
inline bool PrefersLeftFoot(const std::string& name, int id, FootSide side) {
  for (const char* known : LeftFooted)
    if (name == known)
      return true;
  for (const char* known : RightFootedOnTheLeft)
    if (name == known)
      return false;
  std::uint32_t h = std::uint32_t(id) * 2654435761u;
  h ^= h >> 15;
  h *= 2246822519u;
  h ^= h >> 13;
  return int(h % 100u) < LeftFootShare(side);
}
}  // namespace ufg
