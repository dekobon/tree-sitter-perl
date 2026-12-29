print "${var1}!";
#     ^ string
#           ^ variable
print "${var1}suffix";
#           ^ variable
print "\${var1}!";
#          ^ string
print "text ${var1} tail";
#           ^ variable
print "$var1!";
#      ^ variable
print qq{${var1}!};
#          ^ variable
print "$arr[0] $h{y}";
#       ^ variable
#           ^ number
#                 ^ string
print "$h{\"k\"} $a[\"0\"]";
#       ^ variable
#           ^ string
#                     ^ string
