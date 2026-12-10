\\ a(0) = 1; a(n) = (1/n) * Sum_{k=1..n} (3*k - n) * binomial(2*k,k)^2 * a(n-k). 
a(n) = if(n==0, 1, 1/n * sum(k=1, n,  (3*k - n) * binomial(2*k,k)^2 * a(n-k) ));
for(n=0, 15, print1(a(n), ", "));

\\ a(n) = Sum_{k=0..n} (-16)^(n-k) * binomial(k,n-k) * binomial(2*k,k)^3.
b(n) = sum(k=0, n, (-16)^(n-k) * binomial(k,n-k) * binomial(2*k,k)^3);
for(n=0, 15, print1(a(n)-b(n), ", "));