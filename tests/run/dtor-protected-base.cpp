// expect: exit 3
// [class.dtor]/14, [class.protected]/1: the destructor of D destroys its base class subobject, whose
// protected destructor it can call; default-initializing a D in main invokes only D's destructor.
extern "C" int putchar(int);
struct B { int v = 3; protected: ~B() { putchar('b'); } };
struct D : B { ~D() { putchar('d'); } };
int main() { { D d; } putchar('\n'); D e; return e.v; }
