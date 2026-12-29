// expect: exit 33
// [expr.const.core]/2, [implimits]: recursion in constant evaluation: factorial, Fibonacci, mutual recursion through a
// function declared before and defined after its caller, and 100 nested invocations, within the policy's depth of 512
// (S52)
constexpr int fact(int n) { return n <= 1 ? 1 : n * fact(n - 1); }
constexpr int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
constexpr bool odd(int n);
constexpr bool even(int n) { return n == 0 ? true : odd(n - 1); }
constexpr bool odd(int n) { return n == 0 ? false : even(n - 1); }
static_assert(fact(10) == 3628800);
static_assert(fib(15) == 610);
static_assert(even(10) && odd(7));
constexpr int r(int x) { return x == 0 ? 0 : 1 + r(x - 1); }
static_assert(r(100) == 100);
int main() { return fact(4) + fib(6) + even(4); }
