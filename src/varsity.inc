// Varsity block letters (a letterman jacket's), drawn as thick strokes so they stay sharp at every size: for the
// launcher's title and its KICKOFF button. Only the letters those need.
struct Glyph {
  char ch;
  float w;                                // width, in letter heights
  std::vector<std::vector<ImVec2>> lines; // centre lines, y 0 (top) to 1; the first point again at the end = closed
};
const float kStroke = 0.20f;

const std::vector<Glyph>& varsity() {
  static const std::vector<Glyph> all = [] {
    const float l = 0.10f, r = 0.58f, t = 0.10f, b = 0.90f, c = 0.15f, m = 0.34f, s = 0.07f;
    using P = ImVec2;
    std::vector<Glyph> g;
    const std::vector<P> ring = {P(l, t + c), P(l + c, t), P(r - c, t), P(r, t + c), P(r, b - c), P(r - c, b), P(l + c, b), P(l, b - c), P(l, t + c)};
    g.push_back({'O', 0.68f, {ring}});
    g.push_back({'0', 0.68f, {ring}});
    g.push_back({'C', 0.68f, {{P(r, 0.30f), P(r, t + c), P(r - c, t), P(l + c, t), P(l, t + c), P(l, b - c), P(l + c, b), P(r - c, b), P(r, b - c), P(r, 0.70f)}}});
    g.push_back({'6', 0.68f, {{P(r, 0.26f), P(r, t + c), P(r - c, t), P(l + c, t), P(l, t + c), P(l, b - c), P(l + c, b), P(r - c, b), P(r, b - c), P(r, 0.46f + c), P(r - c, 0.46f), P(l, 0.46f)}}});
    const float x = 0.14f, nr = 0.64f;
    g.push_back({'N', 0.78f, {{P(x, t), P(x, b)}, {P(nr, t), P(nr, b)}, {P(x + 0.03f, t + 0.08f), P(nr - 0.03f, b - 0.08f)}, {P(x - s, t), P(x + s, t)},
                              {P(x - s, b), P(x + s, b)}, {P(nr - s, t), P(nr + s, t)}}});
    g.push_back({'A', 0.76f, {{P(x, b), P(x, t + 0.19f), P(x + 0.17f, t), P(0.62f - 0.17f, t), P(0.62f, t + 0.19f), P(0.62f, b)}, {P(x, 0.60f), P(0.62f, 0.60f)},
                              {P(x - s, b), P(x + s, b)}, {P(0.62f - s, b), P(0.62f + s, b)}}});
    g.push_back({'F', 0.70f, {{P(x, t), P(x, b)}, {P(x - s, t), P(0.58f, t)}, {P(0.58f, t), P(0.58f, 0.24f)}, {P(x, 0.50f), P(0.42f, 0.50f)}, {P(x - s, b), P(x + s, b)}}});
    g.push_back({'T', 0.72f, {{P(0.36f, t), P(0.36f, b)}, {P(l, t), P(0.62f, t)}, {P(l, t), P(l, 0.22f)}, {P(0.62f, t), P(0.62f, 0.22f)}, {P(0.36f - s, b), P(0.36f + s, b)}}});
    g.push_back({'B', 0.72f, {{P(x, t), P(0.62f - c, t), P(0.62f, t + c), P(0.62f, 0.40f), P(0.52f, 0.50f), P(0.62f, 0.60f), P(0.62f, b - c), P(0.62f - c, b), P(x, b)},
                              {P(x, t), P(x, b)}, {P(x, 0.50f), P(0.44f, 0.50f)}, {P(x - s, t), P(x + s, t)}, {P(x - s, b), P(x + s, b)}}});
    g.push_back({'L', 0.68f, {{P(x, t), P(x, b)}, {P(x - s, t), P(x + s, t)}, {P(x - s, b), P(0.58f, b)}, {P(0.58f, b), P(0.58f, 0.76f)}}});
    g.push_back({'K', 0.76f, {{P(x, t), P(x, b)}, {P(x - s, t), P(x + s, t)}, {P(x - s, b), P(x + s, b)}, {P(0.60f, t + 0.02f), P(x + 0.06f, 0.56f)},
                              {P(0.30f, 0.44f), P(0.60f, b - 0.02f)}, {P(0.60f - s, t), P(0.60f + s * 0.8f, t)}, {P(0.60f - s, b), P(0.60f + s * 0.8f, b)}}});
    g.push_back({'I', 0.40f, {{P(0.20f, t), P(0.20f, b)}, {P(0.20f - s - 0.03f, t), P(0.20f + s + 0.03f, t)}, {P(0.20f - s - 0.03f, b), P(0.20f + s + 0.03f, b)}}});
    (void)m;
    return g;
  }();
  return all;
}
const Glyph* varsity_glyph(char ch) {
  for (const Glyph& g : varsity())
    if (g.ch == ch) return &g;
  return nullptr;
}
const float kLetterGap = 0.13f, kWordGap = 0.34f;
float varsity_width(const char* s, float h) {
  float w = 0;
  for (; *s; ++s)
    if (const Glyph* g = varsity_glyph(*s)) w += g->w + kLetterGap;
    else w += kWordGap;
  return (w - kLetterGap) * h;
}
void varsity_pass(ImDrawList* dl, ImVec2 at, float h, float thick, ImU32 col, const char* s) {
  std::vector<ImVec2> p;
  for (; *s; ++s) {
    const Glyph* g = varsity_glyph(*s);
    if (!g) {
      at.x += kWordGap * h;
      continue;
    }
    for (const auto& line : g->lines) {
      const bool closed = line.front().x == line.back().x && line.front().y == line.back().y;
      p.clear();
      for (std::size_t i = 0; i < line.size() - (closed ? 1 : 0); ++i) p.push_back(ImVec2(at.x + line[i].x * h, at.y + line[i].y * h));
      if (!closed) {  // square ends
        auto grow = [&](ImVec2& e, const ImVec2& from) {
          const float dx = e.x - from.x, dy = e.y - from.y, d = std::sqrt(dx * dx + dy * dy);
          if (d > 0) e.x += dx / d * thick * 0.5f, e.y += dy / d * thick * 0.5f;
        };
        const ImVec2 a = p[1], b = p[p.size() - 2];
        grow(p.front(), a);
        grow(p.back(), b);
      }
      dl->AddPolyline(p.data(), int(p.size()), col, closed ? ImDrawFlags_Closed : 0, thick);
    }
    at.x += (g->w + kLetterGap) * h;
  }
}
// The felt patch: a dark shadow, an outline in the second color, the letters.
void varsity_text(ImDrawList* dl, ImVec2 at, float h, ImU32 fill, ImU32 edge, ImU32 shadow, const char* s) {
  const float t = kStroke * h, e = 0.085f * h;
  varsity_pass(dl, ImVec2(at.x + 0.07f * h, at.y + 0.07f * h), h, t + e, shadow, s);
  varsity_pass(dl, at, h, t + e, edge, s);
  varsity_pass(dl, at, h, t, fill, s);
}
