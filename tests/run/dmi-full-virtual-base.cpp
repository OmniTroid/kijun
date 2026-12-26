// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [class.base.init]/7: a virtual base class's default member initializer, used by the most
// derived object's constructor (complete-object mode) and not by E's in base-subobject mode
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct V { int y = S().v; };
struct E : virtual V { M m; };
struct D : E { M m2; };
int main() { D d; putchar('|'); E e; putchar('\n'); }
