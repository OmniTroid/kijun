// [dcl.pre]/13: if the converted constant-expression is true, the declaration has no effect and the
// static_assert-message is an unevaluated operand, so M.size() and M.data() need only be implicitly convertible
// to std::size_t and pointer to const char (/12), not constant expressions. Clang rejects the declaration
// (catalogue entry static-assert-message-not-constant).
struct M {
  unsigned long size() const { return 1; }
  const char* data() const { return "x"; }
};
static_assert(true, M());
int main() { return 0; }
