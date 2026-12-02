// Custom function to reverse a string in place
void reverse(char *str, int length)
{
    int start = 0;
    int end = length - 1;
    while (start < end)
    {
        char temp = str[start];
        str[start] = str[end];
        str[end] = temp;
        start++;
        end--;
    }
}

// Custom int-to-string function
char *custom_itoa(int num, char *str)
{
    int i = 0;
    int isNegative = 0;

    // Handle 0 explicitly, otherwise an empty string is generated
    if (num == 0)
    {
        str[i++] = '0';
        str[i] = '\0';
        return str;
    }

    // Handle negative numbers
    if (num < 0)
    {
        isNegative = 1;

        // Handle INT_MIN edge case to prevent overflow when negating
        if (num == -2147483648)
        {
            // Directly copy INT_MIN as a string
            char *min_str = "-2147483648";
            while (*min_str)
            {
                str[i++] = *min_str++;
            }
            str[i] = '\0';
            return str;
        }

        num = -num;
    }

    // Process individual digits from right to left
    while (num != 0)
    {
        int rem = num % 10;
        str[i++] = rem + '0'; // Convert digit to ASCII character
        num = num / 10;
    }

    // Append negative sign if necessary
    if (isNegative)
    {
        str[i++] = '-';
    }

    str[i] = '\0'; // Null-terminate string

    // Reverse the string since digits were extracted backward
    reverse(str, i);

    return str;
}