// expect: ill-formed
// [dcl.init.aggr]/5: an array member is not initialized by an expression
struct A { int arr[2]; int y; };
int main() { A a = {.arr = 5, .y = 2}; return a.arr[0] * 10 + a.arr[1] + a.y * 100; }
