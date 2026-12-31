// expect: ill-formed
// [stmt.pre]/1: an init-statement is not a static_assert-declaration
int main() { switch (static_assert(true); 1) { default: return 0; } }
