// expect: not in the reference yet
// [basic.start.term]/3, [expr.const.defns]/3 (S63): the constant destruction of h, decided at termination, meets a pointer
// value into an object with dynamic storage duration
struct H { int* p; constexpr ~H() { delete p; } };
H h{new int(5)};
int main() { return *h.p - 5; }
