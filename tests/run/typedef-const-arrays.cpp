// expect: exit 20
// [basic.type.qualifier]/3: cv-qualifiers applied to an array type attach to its elements, as in its
// example (`CC arr1[5]` and `const CA arr2` are both arrays of 5 const char); an array of const elements
// through an alias of a const type (`typedef CI A[2];`), `const` and an alias of an array type
// (`typedef A const CA;`, `const B x`), and an array of such arrays (`R x[3]`)
typedef char CA5[5];
typedef const char CC;
CC arr1[5] = { 0 };
const CA5 arr2 = { 0 };
typedef const int CI;
typedef CI A[2];
typedef A const CA;
typedef int B[2];
typedef const B CB;
typedef const int R[2];
A a = {1, 2};
CA ca = {3, 4};
const B b = {5, 6};
CB cb = {7, 8};
R r[3] = {{1, 1}, {1, 1}, {1, 1}};
const int y[3][2] = {{1, 1}, {1, 1}, {1, 1}};
int main() {
  const int* p = a;
  const int* q = b;
  const int* s = r[1];
  return sizeof(arr1) + sizeof(arr2) - 10 + p[0] + ca[1] + q[1] + cb[0] + s[1] + y[2][1] + sizeof(r) / sizeof(int) - 6;
}
