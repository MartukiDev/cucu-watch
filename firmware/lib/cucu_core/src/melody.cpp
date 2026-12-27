#include "melody.h"

#include <cstdlib>

namespace cucu {

uint32_t melodyKey(const std::string& id) { return strtoul(id.substr(0, 8).c_str(), nullptr, 16); }

std::vector<Note> parseNotes(const std::string& text) {
  std::vector<Note> notes;
  const char* at = text.c_str();
  while (*at) {
    long values[2];
    for (int i = 0; i < 2; ++i) {
      char* end;
      values[i] = strtol(at, &end, 10);
      if (end == at || values[i] < 0 || values[i] > 15000 || (i == 0 && *end != ',')) return {};
      if (i == 1 && *end && *end != ',') return {};
      if (*end && !end[1]) return {};  // coma al final
      at = *end ? end + 1 : end;
    }
    if (values[1] == 0 || notes.size() == MAX_NOTES) return {};
    notes.push_back({static_cast<uint16_t>(values[0]), static_cast<uint16_t>(values[1])});
  }
  return notes;
}

// Una por línea: id|notas|nombre
std::string serialize(const std::vector<Melody>& melodies) {
  std::string text;
  for (const Melody& m : melodies) {
    text += m.id + "|";
    for (size_t i = 0; i < m.notes.size(); ++i)
      text += (i ? "," : "") + std::to_string(m.notes[i].hz) + "," + std::to_string(m.notes[i].ms);
    text += "|" + m.name + "\n";
  }
  return text;
}

std::vector<Melody> parseMelodies(const std::string& text) {
  std::vector<Melody> melodies;
  for (size_t start = 0, end; (end = text.find('\n', start)) != std::string::npos; start = end + 1) {
    const std::string line = text.substr(start, end - start);
    const size_t first = line.find('|');
    const size_t second = first == std::string::npos ? first : line.find('|', first + 1);
    if (second == std::string::npos) continue;
    Melody m{line.substr(0, first), line.substr(second + 1), parseNotes(line.substr(first + 1, second - first - 1))};
    if (!m.notes.empty() && melodies.size() < MAX_MELODIES) melodies.push_back(std::move(m));
  }
  return melodies;
}

}  // namespace cucu
