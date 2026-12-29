// expect: undefined
// [basic.life]/1, /7, [class.union.general]/2 (S60): a virtual call through a polymorphic variant member after another
// member became active
struct P { virtual int f() const { return 4; } };
union U { P p; int i; U() : p() {} ~U() {} };
int main() { U u; u.i = 3; return u.p.f(); }
