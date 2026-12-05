#include "lexer.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *get_input(void) {
	char *buffer = NULL;
	int bufsize = 0;
	int received_input = 0;
	char line[5];
	while (fgets(line, 5, stdin) != NULL)
	{
		received_input = 1;
		int addby = 0;
		char *newln = strchr(line, '\n');
		if (newln != NULL)
			addby = newln - line;
		else
			addby = 5 - 1;
		buffer = (char *)realloc(buffer, bufsize + addby);
		memcpy(&buffer[bufsize], line, addby);
		bufsize += addby;
		if (newln != NULL)
			break;
	}
	if (!received_input)
		return NULL;
	buffer = (char *)realloc(buffer, bufsize + 1);
	buffer[bufsize] = 0;
	return buffer;
}

tokenlist *new_tokenlist(void) {
	tokenlist *tokens = (tokenlist *)malloc(sizeof(tokenlist));
	tokens->size = 0;
	tokens->items = (char **)malloc(sizeof(char *));
	tokens->items[0] = NULL; /* make NULL terminated */
	return tokens;
}

void add_token(tokenlist *tokens, char *item) {
	int i = tokens->size;

	tokens->items = (char **)realloc(tokens->items, (i + 2) * sizeof(char *));
	tokens->items[i] = (char *)malloc(strlen(item) + 1);
	tokens->items[i + 1] = NULL;
	strcpy(tokens->items[i], item);

	tokens->size += 1;
}

tokenlist *get_tokens(char *input) {
	char *buf = (char *)malloc(strlen(input) + 1);
	strcpy(buf, input);
	tokenlist *tokens = new_tokenlist();
	char *cursor = buf;

	while (*cursor != '\0') {
		char *start;

		while (isspace((unsigned char)*cursor))
			cursor++;
		if (*cursor == '\0')
			break;

		if (*cursor == '"') {
			start = cursor++;
			while (*cursor != '\0' && *cursor != '"')
				cursor++;
			if (*cursor == '"')
				cursor++;
		} else {
			start = cursor;
			while (*cursor != '\0' && !isspace((unsigned char)*cursor))
				cursor++;
		}

		if (*cursor != '\0')
			*cursor++ = '\0';
		add_token(tokens, start);
	}
	free(buf);
	return tokens;
}

void free_tokens(tokenlist *tokens) {
	for (size_t i = 0; i < tokens->size; i++)
		free(tokens->items[i]);
	free(tokens->items);
	free(tokens);
}
