// expect: exit 0
// [expr.add]/4, /5: pointer arithmetic within an array object and to the element past its end, an object that is
// not an array element being the element of a single-element array, and the difference of two pointers into one
// array; the null pointer value plus zero is null
int a[4];
int g;
constexpr int* p = a + 1;
constexpr int* q = p + 2;
constexpr int* r = q - 3;
constexpr int* past = &g + 1;
constexpr int* n = nullptr;
static_assert(q - p == 2 && p - q == -2 && r == a && a + 4 - a == 4);
static_assert(past - &g == 1 && past != &g && past - 1 == &g);
static_assert(n + 0 == nullptr && n - n == 0);
int main() { return (q - p) - 2; }
