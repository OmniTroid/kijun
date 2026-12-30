// expect: ill-formed
// [expr.new]/20, [basic.stc.dynamic.general]/2: without <new>, the only allocation functions are the implicitly declared
// operator new(std::size_t) and operator new(std::size_t, std::align_val_t), neither viable for the argument list
// (sizeof(int), &i)
int main() { int i = 1; new (&i) int(5); return i; }
