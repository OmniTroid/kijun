// expect: exit 3
// [class.base.init]/13: a default member initializer that binds a reference member to a temporary is ill-formed only where it is used; aggregate initialization with a clause for the member does not use it
struct S { const int& r = 5; int k; };
int x = 3;
int main() { S s{x, 1}; return s.r; }
