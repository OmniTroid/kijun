// expect: ill-formed
// [expr.const.core]/2: a modification of an object whose lifetime did not begin within the evaluation is not a constant expression, through a const_cast too
const int c = 1;
static_assert((*const_cast<int*>(&c) = 2) == 2);
int main() {}
