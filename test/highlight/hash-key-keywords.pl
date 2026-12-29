$h{sub};
#  ^ string
my %h = (require => 1);
#          ^ string
$h{state};
#   ^ string
$h{- sub};
#     ^ string
$h{- sub { 1 }};
#     ^ keyword
@h{sub => 1};
#   ^ string
sub f { 1 }
# <- keyword
my $g = sub { 1 };
#       ^ keyword
require Foo;
# <- keyword
