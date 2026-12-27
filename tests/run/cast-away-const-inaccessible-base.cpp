// expect: exit 3
// [expr.cast]/4: the static_cast of a static_cast followed by a const_cast converts to an inaccessible base class
struct B { int b; };
struct D : private B { D() { b = 3; } int get() const { return b; } };
const D dd;
int main() {
  B& b = (B&)dd;
  B* p = (B*)&dd;
  return &b == p ? p->b : 0;
}
