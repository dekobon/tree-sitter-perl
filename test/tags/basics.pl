package Example; sub hello { return 1; }
#       ^ definition.module

sub greet { hello(); }
#   ^ definition.function

    greet(); hello();
#   ^ reference.call

method greet_all { greet(); }
#      ^ definition.function
#                  ^ reference.call

method m($x) { 1 }
#      ^ definition.function

    greet { 1 }
sub after { 2 }
#   ^ definition.function

$x = 1 if $y
sub after_modifier { 3 }
#   ^ definition.function
