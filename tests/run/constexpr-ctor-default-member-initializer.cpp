// expect: exit 9
// [class.base.init]/9, [intro.execution]/5: a default member initializer a user-provided constexpr constructor uses is a
// full-expression of its own, its temporary destroyed before the next member's initialization (S32), in the constant
// evaluation as at run time: 1 (the temporary's destructor), then the constructor's body (9 = 1 * 10 - 1)
struct T { int* log; constexpr ~T() { *log = *log * 10 + 1; } };
struct S {
  int* p;
  int a = T{p}.log == p ? 1 : 0;
  constexpr S(int* q) : p(q) { *p = *p * 10 - a; }
};
constexpr int f() { int r = 0; S s(&r); return r; }
static_assert(f() == 9);
int main() { return f(); }
