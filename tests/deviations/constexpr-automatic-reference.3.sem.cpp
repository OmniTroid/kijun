// expect: exit 5
// [expr.const.init]/1, /2, /3: a constexpr reference at block scope bound to a temporary whose lifetime is extended
// to its own, a constituent value of the variable, constexpr-referenceable there
int main() { constexpr const int& r = 5; return r; }
