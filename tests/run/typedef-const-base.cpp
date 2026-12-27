// expect: exit 15
// [class.derived.general]/2: a class-or-decltype denoting a cv-qualified class type denotes the class, its
// cv-qualifiers ignored: a base-specifier and a mem-initializer-id through a type alias of `const B`,
// unqualified and qualified; the derived class's members are not const
struct B { int a; B(int x) : a(x) {} };
typedef const B CB;
namespace N { typedef const B NB; }
struct D : CB { int b; D() : CB(4), b(1) {} };
struct E : N::NB { E() : N::NB(5) {} };
struct A { int v; };
typedef const A CA;
struct F : CA { int w; };
int main() {
  D d;
  d.a = 6;
  E e;
  F f{{3}, 1};
  f.v = 2;
  B& rb = d;
  return rb.a + d.b + e.a + f.v + f.w;
}
