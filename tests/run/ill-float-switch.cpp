// expect: ill-formed
// [stmt.switch]/2: the condition shall be of integral or enumeration type
int main() { switch (1.0) { default: return 1; } }
