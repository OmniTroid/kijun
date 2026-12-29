// expect: exit 3
// [basic.start.term]/3, [class.temporary]/6, /11: the temporary a reference that is not constexpr extends to static storage
// duration, of a class with a user-provided constexpr destructor that modifies only it, has constant destruction (S58), as
// does the temporary of a reference member of an aggregate with static storage duration; both are destroyed after every
// other object with static storage duration.
struct D { int v; constexpr ~D() { v = 0; } };
struct A { const D& r; int w; };
const D& t = D{2};
A x{D{1}, 0};
int main() { return t.v + x.r.v; }
