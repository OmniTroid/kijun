// expect: exit 0
// [dcl.fct]/5, [dcl.fct.default]/1 (S93): a default argument of an adjusted parameter initializes the pointer
int f(int a[] = nullptr) { return a != nullptr; }
int main() { return f(); }
