// expect: exit 0
// [class.copy.assign]/3, [dcl.init.ref]/5.3, [class.temporary]/2 (S91): the parameter of a move assignment operator binds the
// temporary a class prvalue materializes, which is not a const object, so the operator may modify its source
struct S { int v = 1; S& operator=(S&& o) { v = o.v; o.v = 9; return *this; } };
int main() { S a; a = S(); S b; b.v = 4; a = static_cast<S&&>(b); return a.v + b.v - 13; }
