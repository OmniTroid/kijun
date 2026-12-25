// expect: not in the reference yet
// [except.spec]: a noexcept-specifier on a function that is not a member
int f() noexcept { return 2; }
int main() { return f(); }
