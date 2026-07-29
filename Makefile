C = g++
NAME = transfer

.PHONY: all $(NAME)

all: $(NAME)

$(NAME): $(NAME).cpp
	$(C) $^ -o $(NAME)