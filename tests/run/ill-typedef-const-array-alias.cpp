// expect: ill-formed
// [basic.type.qualifier]/3: a type alias of `const A` with `A` an array type is an array of const elements;
// was accepted before S39
typedef int A[2];
typedef const A CA;
CA x = {1, 2};
int main() { x[0] = 1; return 0; }
