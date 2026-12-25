// expect: exit 1
// A defaulted or implicit destructor is not trivial when a member's is not ([class.dtor]/8);
// a destructor defined outside its class ([class.mfct]/2)
extern "C" int putchar(int);
struct T { char c; ~T(); };
T::~T() { putchar(c); }
struct D { T t; ~D() = default; };
struct E { int k; D d[2]; };
int main() {
  { D d{{'a'}}; }
  { E e{0, {{{'x'}}, {{'y'}}}}; }
  putchar('\n');
  return 1;
}
