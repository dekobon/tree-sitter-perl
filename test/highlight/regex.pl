$x =~ m!hello!;
#        ^ string.regexp
my $r = qr/hello/;
#           ^ string.regexp
$x =~ s/hello/bye/;
#        ^ string.regexp
$x =~ /hello/;
#       ^ string.regexp
$x =~ m{^a{2}$};
#        ^ string.regexp
#            ^ string.regexp
$x =~ s|a$v\n|$w|g;
#       ^ string.regexp
#         ^ variable
$x =~ m/a$y\b/;
#         ^ variable
#       ^ string.regexp
