// expect: exit 0
// [expr.dynamic.cast]/9: a downcast from a private base class subobject fails, though the most derived
// object is of the target class; so does one from a protected base class subobject, to the class
// whose base it is and to a class derived from it
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct C : private A { A* get() { return this; } };
struct PB : protected A { A* get() { return this; } };
struct PC : public PB { };
int main() {
  C c; A* ap = c.get(); putchar(dynamic_cast<C*>(ap) == nullptr ? 'y' : 'n');
  PC pc; A* q = pc.get();
  putchar(dynamic_cast<PC*>(q) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<PB*>(q) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<void*>(q) == static_cast<void*>(&pc) ? 'y' : 'n');
  putchar('\n'); return 0;
}
