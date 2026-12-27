// expect: exit 0
// [expr.const.core]/2: the temporary of a cast to a reference type (and of functional notation with a braced-init-list)
// is created within the evaluation of the constant expression, so reading it is constant
typedef const int& CR;
static_assert(static_cast<const int&>(2) == 2);
static_assert(CR{4} == 4 && CR(5) == 5 && (const int&)6 == 6 && CR{} == 0);
static_assert(static_cast<const long&>(7) == 7);
int main() { return 0; }
