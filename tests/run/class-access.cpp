// expect: exit 15
// [class.access.general]/3, [dcl.init.aggr]/1, [dcl.init.list]/3: a class with private
// members is not an aggregate; it is value-initialized by {} and copied
class Hidden { int secret; public: int open; };
struct Mixed { int a; private: int b; public: int c; };
struct Sname { int Sname; };   // [class.mem.general]/26: allowed without a user-declared constructor
Hidden give() { Hidden h{}; h.open = 4; return h; }
int main() {
  int r = 0;
  Hidden h{};
  if (h.open == 0 && sizeof(Hidden) == 8) r += 1;
  Hidden g = give();
  Hidden k = g;
  if (k.open == 4) r += 2;
  Mixed m = {};
  m.c = 3;
  Mixed n = m;
  if (n.c == 3 && n.a == 0) r += 4;
  Sname s = {5};
  if (s.Sname == 5) r += 8;
  return r;
}
