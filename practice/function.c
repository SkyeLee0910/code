#include <stdio.h>

double cube(double x)
{
    double result = x * x * x;
    return result;
}

int main()
{
    printf("Answer: %f\n", cube(3.0));
    return 0;
}

