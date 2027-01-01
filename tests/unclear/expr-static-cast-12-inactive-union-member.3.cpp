// Probe of docs/UNCLEAR.md's [expr.static.cast]/12 entry (S84), in constant evaluation, the member c active. Same commands as .2.
// Observed 2027-01-01: clang 21.1.8 rejects (the conversion from void*, as in .2); GCC 16.2.0 accepts (catalogue
// constexpr-void-pointer-interconvertible-member). kijun: ill-formed, as Clang.
union U { char c; int i; };
constexpr int f() {
  U u;
  u.c = 3;
  void* v = &u;
  char* p = static_cast<char*>(v);
  return *p;
}
static_assert(f() == 3);
int main() { return 0; }
