// expect: ill-formed
// [basic.lookup.general]/4: in the class after the data member, `x` finds the data member, the member
// class discarded, so it does not name the return type of a member function
struct S { struct x { int v; }; int x; x f(); };
int main() { return 0; }
