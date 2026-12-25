// expect: exit 12
// [basic.start.static]: static storage is zero-initialized; initialization in order
int z;
int a = 5;
int b = a + 2;
int arr[3];
int next() { return ++z; }
int main() { next(); next(); return z + b + arr[0] + arr[2] + (a - 2); }
