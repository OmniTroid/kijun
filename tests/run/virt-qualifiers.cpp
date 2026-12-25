// expect: exit 64
// [class.virtual]/2, [basic.scope.scope]/3: overriders with cv- and ref-qualifiers correspond to the
// virtual functions with the same qualifiers; /7: the same ref-qualifier; overload resolution chooses
// among them by the object expression ([over.match.funcs.general]/4), then the call is virtual
struct B { virtual int f() & { return 1; } virtual int f() && { return 2; } virtual int g() const { return 3; } int g() { return 4; } };
struct D : B { int f() & override { return 10; } int f() && override { return 20; } int g() const override { return 30; } };
int main() { D d; B& b = d; const B& cb = d; return b.f() + D().f() + cb.g() + b.g(); }
