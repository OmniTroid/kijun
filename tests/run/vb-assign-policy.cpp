// expect: exit 0
// [class.copy.assign]/12: it is unspecified whether the implicitly-defined assignment operator assigns a
// virtual base class subobject more than once. Policy (MODEL.md 14, DESIGN.md component 1,
// --vbase-assign each, as Clang and GCC): each implicitly-defined assignment operator assigns its direct
// base classes, virtual ones included, so V is assigned once by each direct base class that has it (D: by
// A, B and its own virtual base-specifier; H: by G's A and B and by H's A); a user-provided assignment
// operator (W's) does what it says. With --vbase-assign once: V once for each object assigned, first.
extern "C" int putchar(int);
struct V { V& operator=(const V&) { putchar('V'); return *this; } };
struct W : virtual V { W& operator=(const W&) { putchar('W'); return *this; } };
struct A : virtual V { };
struct B : virtual V { };
struct D : A, B, virtual V { };
struct E : W, A { };
struct G : virtual A, virtual B { };
struct H : G, virtual A { };
int main() {
  D d, e; d = e; putchar('\n');
  E x, y; x = y; putchar('\n');
  G g, g2; g = g2; putchar('\n');
  H h, h2; h = h2; putchar('\n');
}
