// expect: not in the reference yet
// [dcl.pre]/12: a static_assert-message that is not an unevaluated-string is an expression M with M.size() and
// M.data(); the subset stops at the constexpr member functions such a class has (a constexpr function is not in the
// reference yet), and at a message that is an expression
struct M {
  constexpr unsigned long size() const { return 1; }
  constexpr const char* data() const { return "x"; }
};
static_assert(true, M());
int main() { return 0; }
