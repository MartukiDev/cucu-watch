#include "pages.h"

#include <algorithm>
#include <cstdio>

namespace cucu {

Pages paginate(const std::string& text) {
  std::vector<std::string> lines;
  std::string line, word;
  const auto endLine = [&] {
    if (!line.empty()) lines.push_back(line);
    line.clear();
  };
  const auto endWord = [&] {
    if (word.empty()) return;
    if (!line.empty() && line.size() + 1 + word.size() <= LCD_COLS) {
      line += ' ' + word;
    } else {
      endLine();
      while (word.size() > LCD_COLS) {
        lines.push_back(word.substr(0, LCD_COLS));
        word.erase(0, LCD_COLS);
      }
      line = word;
    }
    word.clear();
  };
  for (char c : text) {
    if (c != ' ' && c != '\n') { word += c; continue; }
    endWord();
    if (c == '\n') endLine();
  }
  endWord();
  endLine();

  Pages pages;
  for (size_t i = 0; i < lines.size(); i += TEXT_ROWS)
    pages.emplace_back(lines.begin() + i, lines.begin() + std::min(i + TEXT_ROWS, lines.size()));
  return pages;
}

Frame messageScreen(const Pages& pages, uint32_t elapsedMs, bool unread, bool replied) {
  Frame frame;
  frame.put(0, 0, unread ? "Mensaje nuevo ♥" : replied ? "Respondido ♥" : "Mensaje ♥");
  if (pages.empty()) return frame;
  const size_t page = elapsedMs / PAGE_MS % pages.size();
  if (pages.size() > 1) frame.right(0, std::to_string(page + 1) + "/" + std::to_string(pages.size()));
  for (size_t i = 0; i < pages[page].size(); ++i) frame.putEncoded(i + 1, 0, pages[page][i]);
  return frame;
}

Frame alarmScreen(const Pages& pages, int hour, int minute, uint32_t elapsedMs) {
  Frame frame;
  char time[6];
  snprintf(time, sizeof(time), "%02u:%02u", static_cast<unsigned>(hour) % 24, static_cast<unsigned>(minute) % 60);
  if (pages.empty()) {
    frame.center(1, "¡Alarma!");
    frame.center(2, time);
    return frame;
  }
  frame.put(0, 0, "Recordatorio");
  frame.right(0, time);
  const auto& page = pages[elapsedMs / PAGE_MS % pages.size()];
  for (size_t i = 0; i < page.size(); ++i) frame.putEncoded(i + 1, 0, page[i]);
  return frame;
}

uint32_t messageRotationMs(const Pages& pages) {
  return pages.empty() ? 0 : std::max<uint32_t>(6000, pages.size() * PAGE_MS);
}

}  // namespace cucu
