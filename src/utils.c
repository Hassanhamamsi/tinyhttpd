/*
 * utils.c
 * TODO: implement all functions declared in include/utils.h
 */
#include "../include/utils.h"


Error safe_strncpy(char *dst, const char *src, size_t max_size){
        if ( dst == NULL || src == NULL)
        {
            return ERR_NULL;
        }if (max_size == 0) return ERR_INVALID_SIZE;
        
        size_t i = 0;
        while (src[i] != '\0' && i < max_size - 1)
        {
            dst[i] = src[i];
            i++;
        }
        dst[i] = '\0';
        return SUCCESS;

}

Error str_to_uint(const char *str, uint32_t *out)
{
    
    if (str == NULL || out == NULL)
        return ERR_NULL;

   
    if (str[0] == '\0')
        return ERR_EMPTY;

    
    uint32_t result = 0;

    for (size_t i = 0; str[i] != '\0' ; i++)
    {
        if (str[i] < '0' || str[i] > '9')
        {
            return ERR_INVALID_CHAR;
        }
        
        uint32_t digit = str[i] - '0';
        if (result > (0xFFFFFFFF - digit) / 10)
        {
            return ERR_OVERFLOW;
        }    
        result = result * 10 + digit;
    }
    *out = result;
    return SUCCESS;
}




Error str_to_port(const char *str, uint16_t *out){

    uint32_t temp = 0;
    
    Error err = str_to_uint(str, &temp);
    if (err != SUCCESS)
        return err;

    if (temp > 65535 || temp < 1024 )
    {
        return ERR_INVALID_PORT;
    }

    *out = (uint16_t)temp;    
    return SUCCESS;

}




Error hex_char_to_int(char c, int *out)
{
    if (out == NULL)
        return ERR_NULL;

    if (c >= '0' && c <= '9')
        *out = c - '0';
    else if (c >= 'a' && c <= 'f')
        *out = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F')
        *out = c - 'A' + 10;
    else
        return ERR_INVALID_CHAR;

    return SUCCESS;
}