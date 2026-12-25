// expect: ill-formed
// [class.virtual]/4: the implicitly declared destructor of D overrides the virtual destructor of B,
// marked final ([class.virtual]/2, [basic.scope.scope]/4)
struct B { virtual ~B() final {} };
struct D : B { };
int main() { return 0; }
