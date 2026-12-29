sub hello { return 42; }
#   ^ function
#           ^ keyword
#                  ^ number

my $text = "hello";
#  ^ variable
#            ^ string

hello();
# <- function.call

print "{ $x }", qq{ { $x } }, qq!{ $x }!;
#        ^ variable
#                     ^ variable
#                                  ^ variable
#                   ^ string
print q{ { $x } };
#          ^ !variable

my %h = (and => 1, -x => 2, for => 3, foreach => 4);
#         ^ string
#                   ^ string
#                           ^ string
#                                     ^ string

$h{for};
#  ^ string
$h{foreach};
#  ^ string

for (;;) { 1; }
# <- keyword
foreach (;;) { 1; }
# <- keyword
for my $x (@xs) { $x; }
# <- keyword
foreach my $x (@xs) { $x; }
# <- keyword
$x for @xs;
#  ^ keyword
$x foreach @xs;
#  ^ keyword

method greet($name) { return $name; }
#      ^ function
#             ^ variable
