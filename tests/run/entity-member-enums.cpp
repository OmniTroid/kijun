// expect: exit 31
// [dcl.enum]/5, [class.mem.general]/3, [basic.link]/8: member enumerations and scoped enumerations
// of one name in different classes are distinct enumerations, of different underlying types
struct A {
  enum E : char { a1 = 1 };
  enum class S : short { s = 2 };
};
struct B {
  enum E : long { a1 = 3 };
  enum class S { s = 4 };
};
int pick(A::E) { return 10; }
int pick(B::E) { return 20; }
int main() {
  int r = 0;
  if (sizeof(A::E) == 1 && sizeof(B::E) == sizeof(long)) r += 1;
  if (sizeof(A::S) == sizeof(short) && sizeof(B::S) == sizeof(int)) r += 2;
  if (pick(A::a1) == 10 && pick(B::a1) == 20) r += 4;
  if ((int)A::S::s == 2 && (int)B::S::s == 4) r += 8;
  A::E ae = A::a1;
  B::E be = B::a1;
  if ((int)ae + (int)be == 4) r += 16;
  return r;
}
