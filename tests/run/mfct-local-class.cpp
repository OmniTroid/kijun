// expect: exit 15
// Member functions of a local class, defined in it ([class.local]/2); a variable of the
// enclosing function in an unevaluated operand is not an odr-use ([basic.def.odr]/10, /5);
// a local class of a member function has its access ([class.access.general]/2)
int g = 5;
class Outer {
  int secret;
public:
  int peek() {
    struct Spy { int read(const Outer& o) { return o.secret; } };
    Spy s;
    return s.read(*this);
  }
  void set(int v) { secret = v; }
};
int main() {
  int r = 0;
  int local = 1;
  struct L {
    int v;
    int f() const { return v + g; }
    int size() const { return sizeof(local); }
  };
  L l = {2};
  if (l.f() == 7) r += 1;
  if (l.size() == sizeof(int)) r += 2;
  Outer o;
  o.set(42);
  if (o.peek() == 42) r += 4;
  if (L{3}.f() == 8) r += 8;
  return r;
}
