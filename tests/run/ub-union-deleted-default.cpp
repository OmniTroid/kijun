// expect: undefined
// [class.union.general]/5 (example): X's default constructor is deleted, so y.x.b is modified outside its lifetime
struct X { const int a; int b; }; union Y { X x; int k; }; int main() { Y y = {{1, 2}}; int n = y.x.a; y.k = 4; y.x.b = n; return 0; }
