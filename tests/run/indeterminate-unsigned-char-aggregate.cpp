// expect: exit 0
// [basic.indet]/2: aggregate elements of unsigned char type initialized from an indeterminate value
struct A { unsigned char a; int b; };
int main() { unsigned char* p = new unsigned char; A x = { *p, 3 }; A y{*p, 4}; unsigned char arr[2] = { *p, *p }; (void)arr;
  delete p; return x.b + y.b - 7; }
