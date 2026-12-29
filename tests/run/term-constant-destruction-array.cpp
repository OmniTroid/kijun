// expect: exit 6
// [basic.start.term]/3, [expr.const.defns]/3: an array of a class with a user-provided constexpr destructor that modifies only
// its element has constant destruction ([dcl.init.general]: its elements destroyed in reverse subscript order within the
// hypothetical destruction), and so does a two-dimensional one (S58).
struct D { int v; constexpr ~D() { v = 0; } };
D a[2] = {{1}, {2}};
D b[1][2] = {{{1}, {2}}};
int main() { return a[0].v + a[1].v + b[0][0].v + b[0][1].v; }
