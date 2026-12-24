sub hello { return 42; }
#   ^ function
#           ^ keyword
#                  ^ number

my $text = "hello";
#  ^ variable
#            ^ string

hello();
# <- function.call

my %h = (and => 1, -x => 2);
#         ^ string
#                   ^ string
