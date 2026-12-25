// expect: exit 0
// [class.mi]/6, [class.virtual]/2: an object with a virtual V (shared by A and B) and two non-virtual V
// subobjects (Z's and Y's), each with its own final overrider of V::f: A::f, Z::f and V::f.
extern "C" int putchar(int);
struct V { char v; V() : v('v') { } virtual char f() { return v; } };
struct A : virtual V { char a = 'a'; char f() override { return a; } };
struct B : virtual V { char b = 'b'; };
struct Z : V { char z = 'z'; char f() override { return z; } };
struct Y : V { };
struct D : A, B, Z, Y { };
int main() {
  D d;
  V* pv = (A*)&d; V* pz = (Z*)&d; V* py = (Y*)&d; V* pb = (B*)&d;
  putchar(pv->f()); putchar(pz->f()); putchar(py->f()); putchar(pb->f());
  putchar(pv == pb ? 's' : 'n'); putchar(pv == pz ? 's' : 'n');
  putchar('\n'); return 0;
}
