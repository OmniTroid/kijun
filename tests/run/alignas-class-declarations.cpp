// expect: exit 0
// [dcl.align]/6, [dcl.type.elab]/2 (S77): a class's declarations `class-key attribute-specifier-seq identifier ;` specify the
// alignment its definition specifies, before and after it, at namespace and block scope; a declaration without
// alignment-specifiers specifies none (allowed); a local class, a union and an unnamed class (`alignas(0)` alone on a declaration of
// a class defined without alignment-specifiers: docs/UNCLEAR.md's [dcl.align]/4, /6 entry)
struct alignas(16) S;
struct S;
struct alignas(16) S { int v; };
struct alignas(16) S;
struct S;
struct T;
struct alignas(4) T { int v; };
union alignas(8) U { char c; };
struct alignas(4) { char c; } un;
int main() {
  struct alignas(8) L;
  struct alignas(8) L { char c; };
  struct alignas(8) L;
  static_assert(alignof(S) == 16 && sizeof(S) == 16 && alignof(T) == 4 && alignof(U) == 8 && sizeof(U) == 8);
  static_assert(alignof(L) == 8 && sizeof(L) == 8 && sizeof(un) == 4);
  return 0;
}
