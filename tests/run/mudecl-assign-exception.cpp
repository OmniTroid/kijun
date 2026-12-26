// expect: exit 0
// [except.throw], [namespace.udecl]/12: an exception from B::operator=(int), called through D's
// using-declarator, leaves d as it was; an assignment through it in D's constructor body
struct B {
  int v = 0;
  B& operator=(int x) { if (x < 0) throw x; v = x; return *this; }
};
struct D : B {
  using B::operator=;
  int w;
  D() : w(1) { *this = 6; }
};
int main() {
  D d;
  if (d.v != 6) return 1;
  try { d = -1; return 2; } catch (int e) { if (e != -1) return 3; }
  if (d.v != 6 || d.w != 1) return 4;
  return 0;
}
