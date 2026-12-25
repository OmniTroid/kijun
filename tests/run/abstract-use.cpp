// expect: exit 27
// [class.abstract]/2, /4: an abstract class used as a base: its pure virtual function is called by
// the dynamic type of an object of a derived class that overrides it ([expr.call]/2)
struct S { virtual int area() = 0; int twice() { return 2 * area(); } };
struct Q : S { int k; Q(int k) : k(k) {} int area() override { return k * k; } };
int main() { Q q(3); S& s = q; return s.twice() + s.area(); }
