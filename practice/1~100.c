#include <stdio.h>

int main()
{
    int sum = 0;
    int i = 1;
    while (i <= 100)
    {
        sum = sum + i;
        i = i + 1;
    }
    printf("Sum of numbers from 1 to 100 is: %d\n", sum);
    return 0;
}