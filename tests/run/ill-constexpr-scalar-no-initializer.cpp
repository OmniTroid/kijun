// expect: ill-formed
// [dcl.constexpr]/6: a constexpr variable shall be initialized
int main() { constexpr int i; return 0; }
