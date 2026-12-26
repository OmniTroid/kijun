// expect: terminate
// [expr.throw]/3: a throw-expression with no operand when no exception is being handled invokes
// std::terminate.
extern "C" int putchar(int);
int main() { putchar('a'); throw; }
