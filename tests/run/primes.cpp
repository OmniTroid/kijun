// expect: exit 25
// prints the primes below 100
extern "C" int putchar(int);
void number(int n) { if (n >= 10) number(n / 10); putchar('0' + n % 10); }
int main() {
  bool composite[100];
  for (int i = 0; i < 100; i++) composite[i] = false;
  int count = 0;
  for (int i = 2; i < 100; i++) {
    if (composite[i]) continue;
    count++;
    number(i);
    putchar(' ');
    for (int j = i * i; j < 100; j += i) composite[j] = true;
  }
  putchar('\n');
  return count;
}
