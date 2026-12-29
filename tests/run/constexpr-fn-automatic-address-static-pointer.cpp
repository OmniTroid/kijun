// expect: exit 3
// [basic.start.static]/2, [expr.const.init]/2, /3, [stmt.dcl]/3: a block variable with static storage duration initialized
// by a call returning the address of an automatic variable of the function: the value is not constexpr-representable at
// a point of namespace scope, so the initialization is not constant; it is dynamic, the first time control passes
// through the declaration
constexpr const int* id(const int* p) { return p; }
int main() { constexpr int x = 3; static const int* q = id(&x); return *q; }
