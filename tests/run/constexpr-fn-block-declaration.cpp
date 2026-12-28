// expect: exit 1
// [dcl.constexpr]/1, /2: a constexpr function declared at block scope ([dcl.meaning.general]/3), every declaration
// with the specifier, defined at namespace scope
int main() { constexpr int f(); return f(); }
constexpr int f() { return 1; }
