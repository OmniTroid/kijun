// expect: exit 0
// [dcl.constexpr]/1: a constexpr constructor, destructor, member function and assignment operator declared in the class
// and defined outside it, each declaration with the specifier (the example's `pixel::pixel`)
extern "C" int putchar(int);
struct S {
  int v;
  constexpr S(int);
  constexpr ~S();
  constexpr int get() const;
  constexpr S& operator=(const S& o);
};
constexpr S::S(int a) : v(a) {}
constexpr S::~S() { putchar('d'); }
constexpr int S::get() const { return v; }
constexpr S& S::operator=(const S& o) { v = o.v + 1; return *this; }
int main() { S s(3), t(1); t = s; putchar('0' + t.get()); putchar('\n'); return t.get() - 4; }
