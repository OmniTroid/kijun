// expect: ill-formed: line 4: the function 'f' is deleted
// [dcl.fct.def.delete]/2: a call of a deleted function in the body of a constexpr function (S86)
void f(int) = delete;
constexpr int g() { f(1); return 0; }
int main() { return 0; }
