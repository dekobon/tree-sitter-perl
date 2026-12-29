package Example; sub hello { return 1; }
#       ^ definition.module

sub greet { hello(); }
#   ^ definition.function

    greet(); hello();
#   ^ reference.call

method greet_all { greet(); }
#      ^ definition.function
#                  ^ reference.call
