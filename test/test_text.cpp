// Çalıştır: c++ -std=c++17 test/test_text.cpp -o /tmp/test_text && /tmp/test_text
#include <cassert>
#include <iostream>
#include "../kayan_yazi/text.h"

static void print(const std::string &s) {
  auto strip = renderText(s);
  std::cout << s << "\n";
  for (int y = 0; y < 8; y++) {
    for (uint8_t c : strip) std::cout << (c >> y & 1 ? "#" : ".");
    std::cout << "\n";
  }
}

int main() {
  // UTF-8
  assert(renderText("ş") != renderText("s"));
  assert(renderText("ş") != renderText("?"));
  assert(renderText("İ") != renderText("I"));
  assert(renderText("漢") == renderText("?"));
  assert(renderText("\xC5") == renderText("?")); // yarım karakter
  assert(renderText("’") == renderText("'"));
  assert(renderText("").empty());
  assert(renderText("   ").empty());

  // Kaydırma: sağdan girer, soldan çıkınca başa döner
  Scroller s;
  uint8_t cols[WIDTH];
  s.strip = renderText("Uzun bir kayan yazi");
  int w = s.strip.size();
  s.reset();
  s.frame(cols);
  for (uint8_t c : cols) assert(!c);
  s.advance();
  s.frame(cols);
  assert(cols[WIDTH - 1] == s.strip[0]);
  int steps = 1;
  do steps++;
  while (!s.advance());
  assert(steps == WIDTH + w && s.x == WIDTH);

  s.mode = MODE_RIGHT;
  s.reset();
  s.advance();
  s.frame(cols);
  assert(cols[0] == s.strip[w - 1]);

  // Sabit yazı ortalanır, sığmazsa kayar
  s.mode = MODE_STATIC;
  assert(s.effectiveMode() == MODE_LEFT);
  s.strip = renderText("Ali");
  s.reset();
  assert(s.effectiveMode() == MODE_STATIC && s.x == (WIDTH - (int)s.strip.size()) / 2);
  assert(!s.advance());
  s.strip.clear(); // boş metin çökmemeli
  for (Mode m : {MODE_LEFT, MODE_RIGHT, MODE_STATIC}) {
    s.mode = m;
    s.reset();
    for (int i = 0; i < 100; i++) s.advance();
    s.frame(cols);
  }

  // Modül yerleşimi: sol üst piksel
  uint8_t px[WIDTH] = {1}, out[8][MODULES];
  mapRows(px, 0, false, out);
  assert(out[0][0] == 0x80);
  mapRows(px, 1, false, out);
  assert(out[0][0] == 0x01);
  mapRows(px, 2, true, out); // ekran baş aşağı
  assert(out[7][3] == 0x01);
  mapRows(px, 3, false, out);
  assert(out[7][0] == 0x80);

  assert(jsonString("a\"b\\\n") == "\"a\\\"b\\\\\\u000a\"");

  for (const char *t : {"ÇĞİÖŞÜ IO", "çğıöşü iou", "âîû ₺€° ♥", "ABCDEFGHIJKLM", "NOPQRSTUVWXYZ",
                        "abcdefghijklm", "nopqrstuvwxyz", "0123456789", "!\"#$%&'()*+,-./", ":;<=>?@[\\]^_`{|}~"})
    print(t);
  std::cout << "TAMAM\n";
}
