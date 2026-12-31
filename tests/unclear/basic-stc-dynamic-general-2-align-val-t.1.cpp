// [basic.stc.dynamic.general]/2, [expr.new]/20, [expr.delete]/9 (S78): new-expressions and delete-expressions of types with
// new-extended alignment without <new>: the alignment argument "has type std::align_val_t", which no declaration in the
// translation unit introduces.
//   clang++ -std=c++2c -pedantic-errors basic-stc-dynamic-general-2-align-val-t.1.cpp -o a && ./a; echo $?
//   g++     -std=c++2c -pedantic-errors basic-stc-dynamic-general-2-align-val-t.1.cpp -o a && ./a; echo $?
//   nm -u on the object file: _ZnwmSt11align_val_t, _ZdlPvmSt11align_val_t, _ZnamSt11align_val_t, _ZdaPvSt11align_val_t
// Observed (Clang 21.1.8, GCC 16.2.0): both accept with no diagnostic, exit 0; both call the aligned functions, mangled with
// the library's std::align_val_t (St11align_val_t). kijun: exit 0 (no type is needed: the argument is recorded as its value).
struct alignas(32) S { int x = 3; };
struct alignas(64) T { int y = 4; };
int main() { S* p = new S; int r = p->x; delete p; T* q = new T[3]; delete[] q; return r - 3; }
