// expect: exit 7
// [class.qual]/1, [class.member.lookup]/4: a static data member and an enumerator of the base class
// named through the derived class
struct A { static int s; enum { k = 2 }; };
int A::s = 5;
struct B : A { };
int main() { return B::s + B::k; }
