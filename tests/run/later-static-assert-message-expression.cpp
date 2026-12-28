// expect: not in the reference yet
// [dcl.pre]/12: a static_assert-message that is not an unevaluated-string is an expression M with M.size() and
// M.data(), constexpr member functions of its class; since S51 they are declared, and the subset stops at the message
// that is an expression
struct M {
  constexpr unsigned long size() const { return 1; }
  constexpr const char* data() const { return "x"; }
};
static_assert(true, M());
int main() { return 0; }
