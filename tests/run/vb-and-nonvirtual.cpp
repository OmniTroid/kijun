// expect: exit 102
// [class.mi]/7 (its example): AA has two B subobjects, the virtual one X and Y share and Z's;
// X's and Y's B compare equal, Z's is another object
struct B { int x; };
struct X : virtual B { };
struct Y : virtual B { };
struct Z : B { };
struct AA : X, Y, Z { };
int main() { AA aa; aa.X::x = 1; aa.Y::x = 2; aa.Z::x = 3; B* p1 = static_cast<X*>(&aa); B* p2 = static_cast<Y*>(&aa); B* p3 = static_cast<Z*>(&aa);
  return (p1 == p2) * 100 + (p1 == p3) * 10 + aa.X::x; }
