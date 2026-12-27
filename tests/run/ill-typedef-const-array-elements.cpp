// expect: ill-formed
// [basic.type.qualifier]/3: an array of a type alias of a const-qualified type (`typedef CI A[2];`) has const
// elements
typedef const int CI;
typedef CI A[2];
A a = {1, 2};
int main() { a[0] = 3; return 0; }
