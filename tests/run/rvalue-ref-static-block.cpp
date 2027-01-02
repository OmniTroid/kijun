// expect: exit 5
// [basic.stc.static], [class.temporary]/6 (S90): a block variable with static storage duration of rvalue reference type, its
// temporary extended to the end of the program, initialized once
int f() { static int&& r = 3; return ++r; }
int main() { f(); return f(); }
