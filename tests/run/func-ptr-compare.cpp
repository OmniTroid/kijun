// expect: exit 63
// [expr.eq]/4, [conv.bool], [expr.cond] (S92): pointers to functions compare equal iff they point to the same function or are
// both null; a pointer to function converts to true; a conditional of two pointers or of a pointer and nullptr
int g(int x) { return x; }
int h(int x) { return -x; }
bool b = true;
int main() {
  int (*p)(int) = g;
  int (*q)(int) = nullptr;
  int r = 0;
  if (p == &g && p != &h) r += 1;
  if (p != nullptr && q == nullptr && q == 0) r += 2;
  if (!q && p) r += 4;
  r += p ? 8 : 0;
  r += (b ? &g : &h)(16);
  if ((b ? &g : nullptr) == p) r += 32;
  return r;
}
