// expect: exit 0
// [class.base.init]/15: the virtual base classes first, by the constructor of the most derived class,
// in the order of a depth-first left-to-right traversal of the graph of base classes ([I], MODEL.md 14:
// each after its own virtual base classes, V1 before V2, as Clang and GCC do), then the direct base
// classes, then the members; [class.dtor]/13: in the reverse order, the virtual bases last, also for
// a member and for an object of an intermediate class
extern "C" int putchar(int);
struct V1 { V1() { putchar('1'); } ~V1() { putchar('a'); } };
struct V2 : virtual V1 { V2() { putchar('2'); } ~V2() { putchar('b'); } };
struct V3 { V3() { putchar('3'); } ~V3() { putchar('c'); } };
struct M { M() { putchar('m'); } ~M() { putchar('n'); } };
struct B : virtual V3, virtual V2 { M m; B() { putchar('B'); } ~B() { putchar('x'); } };
struct D : B, virtual V1 { M m2; D() { putchar('D'); } ~D() { putchar('y'); } };
struct S { D d; S() { putchar('S'); } };
int main() { { D d; } putchar('\n'); { S s; } putchar('\n'); { B b; } putchar('\n'); }
