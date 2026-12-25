// expect: undefined: conversion of a non-finite value to an integer type [conv.fpint]/1
int main() { double inf = 1e308 * 10; double nan = inf - inf; long l = nan; return l; }
