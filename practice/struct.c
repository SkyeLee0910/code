#include <stdio.h>
#include <string.h>

struct friend
{
    char name[20];
    int age;
    char birthday[20];
    char hobby[50];
};

int main()
{
    struct friend friends[4] = {
        {"Tom", 19, "2007-03-15", "playing basketball watching games"},
        {"Jack", 18, "2007-08-22", "playing games listening to music"},
        {"Leo", 19, "2007-01-09", "fitness photography"},
        {"Sam", 20, "2006-11-30", "coding watching movies"}
    };

    char searchName[20];
    int found = 0;

    printf("Enter the name you want to search: ");
    scanf("%s", searchName);

    for(int i = 0; i < 4; i++)
    {
        if(strcmp(searchName, friends[i].name) == 0)
        {
            printf("\n===== Search Result =====\n");
            printf("Name: %s\n", friends[i].name);
            printf("Age: %d\n", friends[i].age);
            printf("Birthday: %s\n", friends[i].birthday);
            printf("Hobby: %s\n", friends[i].hobby);
            found = 1;
            break;
        }
    }

    if(found == 0)
    {
        printf("No friend found with this name.\n");
    }

    return 0;
}
