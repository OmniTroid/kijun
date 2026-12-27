// expect: exit 0
// [basic.start.static]/2, [class.temporary]/6: an aggregate at namespace scope whose reference member binds a temporary
// initialized by a constant expression is constant-initialized, before any dynamic initialization (S44)
struct T { const int& m; };
int g();
int x = g();
T t{1};
const T u{2};
int g() { return t.m + u.m; }
int main() { return x - 3; }
