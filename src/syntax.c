#include <stdlib.h>
#include <ctype.h>
#include <string.h>

#include "syntax.h"
#include "file.h"

#define SYNTAX_VT_NUMBER "\x1b[31m"
#define SYNTAX_VT_KEYWORD "\x1b[36m"
#define SYNTAX_VT_STRING "\x1b[32m"
#define SYNTAX_VT_COMMENT "\x1b[90m"

static void syntax_cleanup(SyntaxList *output)
{
    for (size_t i = 0; i < output->count; i++) {
        free(output->rows[i].items);
    }

    free(output->rows);
    output->count = 0;
    output->rows = NULL;
}

static bool syntax_prepare_list(SyntaxList *output, const LineList *lines)
{
    if (lines->count == 0) {
        syntax_cleanup(output);
        return true;
    }

    SyntaxRow *rows = malloc(sizeof(SyntaxRow) * lines->count);
    if (rows == NULL) return false;
    
    SyntaxList new_output = {
        .rows = rows,
        .count = 0
    };
    
    for (size_t i = 0; i < lines->count; i++) {
        String line = lines->items[i];

        if (line.length == 0) {
            SyntaxRow row = {0};
            new_output.rows[i] = row;
            new_output.count++;
            continue;
        }
        Syntax *classes = malloc(sizeof(Syntax) * line.length);
        if (classes ==  NULL) return false;
        
        SyntaxRow row = {
            .count = line.length,
            .items = classes
        };
        new_output.rows[i] = row;
        new_output.count++;
    }
    
    syntax_cleanup(output);
    
    *output = new_output;
    
    return true;
}

static bool is_keyword(const String *line, size_t offset, const char **found_chr)
{
    bool found = false;
    const char *line_with_offset = line->data + offset;
    size_t available_length = line->length - offset;
    
    for (size_t i = 0; i < SYNTAX_C_KEYWORD_COUNT; i++) {
        const char *cur = SYNTAX_C_KEYWORDS[i];
        if (strlen(cur) <= available_length) {
            if(memcmp(line_with_offset, cur, strlen(cur)) == 0) {
                *found_chr = cur;
                found = true;
            }
        }
    }
    
    if (found && offset > 0) {
        char to_check = line->data[offset - 1];
        if(isalnum((unsigned char) to_check) || to_check == '_') {
            return false;
        }
    } 
    
    if (found && offset + strlen(*found_chr) < line->length) {
        char to_check = line->data[offset + strlen(*found_chr)];
        if(isalnum((unsigned char) to_check) || to_check == '_') {
            return false;
        }
    }
    
    return found;
}

static void syntax_classify_line(SyntaxRow *output, const String *line, bool *is_inside_string)
{
    int current_syntax = 0;
    const char *found_keyword = NULL;
    bool is_comment_start = false;
    
    for (size_t i = 0; i < line->length;) {
        char to_check = line->data[i];
        
        if (is_comment_start) {
            if (to_check == '/') {
                current_syntax = SYNTAX_COMMENT;
                output->items[i - 1] = current_syntax;
                
                while (i < line->length) {
                    output->items[i] = current_syntax;
                    i++;
                }
                
                is_comment_start = false;
                
                return;
            } else {
                is_comment_start = false;
            }
        }
        
        if (to_check == '"' || *is_inside_string) {
            if (to_check == '"' && *is_inside_string) {
                *is_inside_string = false;
            } else {
                *is_inside_string = true;
            }
            current_syntax = SYNTAX_STRING;
        } else if (to_check == '/') {
            is_comment_start = true;
        } else if (isdigit((unsigned char)to_check)) {
            current_syntax = SYNTAX_NUMBER;
        } else if (is_keyword(line, i, &found_keyword)) {
            current_syntax = SYNTAX_KEYWORD;
            size_t len = strlen(found_keyword);
            while(len) {
                output->items[i] = current_syntax;
                len--;
                i++;
            }
            continue;
        } else {
            current_syntax = SYNTAX_DEFAULT;
        }
        output->items[i] = current_syntax;
        i++;
    }
}

const char *syntax_vt_sequence(Syntax syntax)
{
    switch (syntax) {
        case SYNTAX_NUMBER: return SYNTAX_VT_NUMBER;
        case SYNTAX_KEYWORD: return SYNTAX_VT_KEYWORD;
        case SYNTAX_STRING: return SYNTAX_VT_STRING;
        case SYNTAX_COMMENT: return SYNTAX_VT_COMMENT;
        default: return NULL;
    }
}

bool syntax_prepare_lines(SyntaxList *output, const LineList *lines)
{
    if(!syntax_prepare_list(output, lines)) {
        return false;
    }
    
    bool is_inside_string = false;
    
    for (size_t i =  0; i < output->count; i++) {
        syntax_classify_line(&output->rows[i], &lines->items[i], &is_inside_string);
    }
    
    return true;
}