// expect: undefined: control passes through the definition of a block variable with static storage duration that has been destroyed [basic.start.term]/5
// [basic.start.term]/4, /5: t, initialized during main, after g, is destroyed before g; g's destructor
// then calls use(), and control passes through the definition of the destroyed block variable t.
// Clang and GCC do not diagnose it.
extern "C" int putchar(int);
struct T { int v; T() : v(1) {} ~T() { putchar('t'); } };
int use() { static T t; return t.v; }
struct G { ~G() { putchar('g'); use(); } };
G g;
int main() { use(); return 0; }
