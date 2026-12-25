// expect: ill-formed
// [dcl.init.aggr]/1, [class.access.base]/2: a private base class (by default after `class`) makes it no aggregate
struct B { int b; }; class D : B { public: int d; }; int main() { D x = {1, 2}; return x.d; }
