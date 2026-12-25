// expect: not in the reference yet
// [expr.sizeof]/5, [temp.variadic]: a variadic template and `sizeof...`
template <class... T> int n() { return sizeof...(T); }
int main() { return n<int, int>(); }
