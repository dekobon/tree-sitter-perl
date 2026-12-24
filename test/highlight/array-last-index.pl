my $n = $arrayref->$#*; print 1;
#                             ^ number

my $spaced = $object  ->  $#*; print 2;
#                                    ^ number

my $chained = $object->nested->$#*; print 3;
#                                         ^ number

my $comment = $object-> # preserved comment
#                         ^ comment
  $#*; print 4;
#            ^ number

my $last = $#array; print 5;
#                         ^ number
