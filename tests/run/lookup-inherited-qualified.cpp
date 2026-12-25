// expect: exit 11
// [class.qual]/1, [class.member.lookup]/4: `B::T` and `B::N` find the member types of the base class
// through the derived class
struct A { typedef short T; struct N { int v = 6; }; };
struct B : A { };
B::T t = 3;
int main() { B::N n; return t + n.v + sizeof(B::T); }
