// expect: not in the reference yet
// [enum.udecl]/1, example: a simple-template-id designating the enumeration (templates are not in the reference)
enum E { x };
template<class T> using EE = T;
void g() { using enum EE<E>; }
int main() { g(); return x; }
