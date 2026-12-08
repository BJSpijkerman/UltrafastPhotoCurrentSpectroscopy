In the photocurrent correlation (PC) spectroscope the sample is excited every millisecond giving,
$$
I_{\text{sample}}(t) = I_{\text{total}}(t)N(t),
$$
where $N(t)$ is a square wave with a frequency of $1\,\text{kHz}$ and $I_{\text{total}}$ is the total intensity reaching the sample,
$$
I_{\text{total}}(t)=I_2(t)+I_1(t)M(t),
$$
where $I_2(t)$ is the intensity traveling through arm $2$ of the setup and $I_1(t)$ is the intensity traveling through arm $1$ of the setup and $M(t)$ is a square wave with frequency $500\,\text{Hz}$. The square waves in this case oscillate from $0$ to $1$ and can thus be expressed as,
$$
M(t)=\frac{1}{2}\left[1+\xi(\omega_0 t)\right],\\
N(t)=\frac{1}{2}\left[1+\xi(2\omega_0 t)\right],\\
\xi(t)=\frac{4}{\pi}\sum_{n=0}^{\infty}\frac{1}{2n+1}\sin\left[(2n+1)\omega_0t\right],
$$
where $\omega_0$ is $500\,\text{Hz}$.

In the event of two arms exciting the sample in close succession the material response is non-linear due to for example carrier heating. This adds a non-linear term $C(t,\tau)$ to the total respones,
$$
S(t,\tau)=\left\{S_2(t)+\left[S_1(t)+C(t,\tau)\right]M(t)\right\}N(t).
$$
![[SignalPulsesLIA.png]]
To find the response of the lock-in amplifier we have to calculate,
$$
Signal(\tau)=\frac{1}{\kappa}\int_{t}^{t+\kappa}dt'\,S(t',\tau)\sin(\omega_0t').
$$
Lets expand the terms inside the integral and then calculate them separately.
$$
S(t',\tau)\sin(\omega_0t')=\left\{\frac{S_2(t)}{2}\left[1+\xi(2\omega_0t')\right]+\frac{S_1(t')}{4}\left[1+\xi(\omega_0t')\right]\left[1+\xi(2\omega_0t')\right]\\+\frac{C_1(t',\tau)}{4}\left[1+\xi(\omega_0t')\right]\left[1+\xi(2\omega_0t')\right]\right\}\sin(\omega_0t'),\\
$$
This gives the following terms:
$$
\frac{1}{2}S_2(t')\sin(\omega_0t')\\
\frac{1}{2}S_1(t')\sin(\omega_0t')\\
\frac{1}{2}S_1(t')\sin(\omega_0t')\frac{4}{\pi}\sum_{n=0}^{\infty}\frac{1}{2n+1}\sin\left[(2n+1)2\omega_0t'\right]\\
\frac{1}{2}S_1(t')\sin(\omega_0t')\frac{4}{\pi}\sum_{n=0}^{\infty}\frac{1}{2n+1}\sin\left[(2n+1)2\omega_0t'\right]\frac{4}{\pi}\sum_{n=0}^{\infty}\frac{1}{2n+1}\sin\left[(2n+1)\omega_0t'\right]\\
\frac{1}{2}C(t',\tau)\sin(\omega_0t')\frac{4}{\pi}\sum_{n=0}^{\infty}\frac{1}{2n+1}\sin\left[(2n+1)2\omega_0t'\right]\frac{4}{\pi}\sum_{n=0}^{\infty}\frac{1}{2n+1}\sin\left[(2n+1)\omega_0t'\right]\\
$$
Starting with the first term we calculate,
$$
\frac{1}{\kappa}\int_{t}^{t+\kappa}dt'S_2(t')\sin(\omega_0t')=0,
$$
assuming $S_2(t')\geq0\;\forall\; t' \in \mathcal{R}$ due to the oscillation of $\sin(t)$, the calculation is identical for $1/2\,S_1(t')\sin(\omega_0t')$. To solve the third term we first calculate:
$$
\frac{4}{\pi}\sin(\omega_0t')\sum_{n=0}^{\infty}\sin\left[(2n+1)\omega_0t'\right]=\frac{2}{\pi}\sum_{n=0}^{\infty}\left\{\cos\left[(4n\omega_0+2\omega_0-\omega_0)t'\right]-\cos\left[(4n\omega_0+2\omega_0+\omega_0)t'\right]\right\}\\
=\frac{2}{\pi}\sum_{n=0}^{\infty}\left\{\cos\left[(4n\omega_0+\omega_0)t'\right]-\cos\left[(4n\omega_0+3\omega_0)t'\right]\right\}\\
=\frac{2}{\pi}\sum_{n=0}^{\infty}\left\{\cos\left[(4n+1)\omega_0t'\right]-\cos\left[(4n+3)\omega_t'\right]\right\},
$$
since neither $4n+1$ nor $4n+3$ equals $0\;\forall\;n\geq0$. This leads to the conclusion that the third term also must average out to zero on the same basis as for terms $1$ and $2$. For the fourth and fifth terms we first calculate:
$$
\sin(\omega_0t')\frac{4}{\pi}\sum_{n=0}^{\infty}\frac{1}{2n+1}\sin\left[(2n+1)2\omega_0t'\right]\frac{4}{\pi}\sum_{n=0}^{\infty}\frac{1}{2n+1}\sin\left[(2n+1)\omega_0t'\right]\\
=\frac{8}{\pi^2}\sum_{n=0}^{\infty}\left\{\cos\left[(4n+1)\omega_0t'\right]-\cos\left[(4n+3)\omega_t'\right]\right\}\sum_{n'=0}^{\infty}\frac{1}{2n'+1}\sin\left[(2n'+1)\omega_0t'\right],\\
=\frac{8}{\pi^2}\sum_{n,n'}\frac{1}{(2n+1)(2n'+1)}\left\{\cos\left[(4n+1)\omega_0t'\right]\sin\left[(2n'+1)\omega_0t'\right]\\-\cos\left[(4n+3)\omega_0t'\right]\sin\left[(2n'+1)\omega_0t'\right]\right\},\\
\frac{4}{\pi^2}\sum_{n,n'}\frac{1}{(2n+1)(2n'+1)}\left\{\sin\left[(4n+2n'+2)\omega_0t'\right]+\sin\left[(-4n+2n')\omega_0t'\right]\\-\sin\left[(4n+2n'+4)\omega_0t'\right]+\sin\left[(4n-2n'+2)\right]\right\},
$$
in the situation where the argument in front of $\omega_0t'$ is either $4n+2n'+2$ or $4n+2n'+4$ it is impossible cancel the terms oscillation due to both $n$ and $n'$ being restricted to positive integers, terms carrying these factors thus always vanish inside the integral. The terms having the arguments: $4n-2n'$ and $4n-2n'-2$ however do have solutions that survive integration. These are found by equating the terms to zero and solving for either $n$ or $n'$,
$$
-4n+2n' = 0 =>n'=2n,\\
4n-2n'+2=0=>2n+1.
$$
We thus want to focus on terms that survive the integration which can be expressed as,
$$
\frac{4}{\pi^2}\sum_{n,n'}\frac{1}{(2n+1)(2n'+1)}\left\{\sin\left[(4n-2n'+2)\omega_0t'\right]\delta_{n',2n+1}+\sin\left[(2n'-4n)\right]\delta_{n',2n}\right\},\\
=\frac{4}{\pi^2}\sum_n\left\{\frac{1}{(2n+1)(4n+3)}+\frac{1}{(2n+1)(4n+1)}\right\}=\frac{4}{\pi^2}\sum_n\frac{1}{(n+3/4)(n+1/4)}.
$$
To get to the actual solution we must now split the fraction again,
$$
\frac{1}{(n+3/4)(n+1/4)}=\frac{A}{n+3/4}+\frac{B}{n+1/4},\\
1 = A(n+1/4) + B(n+3/4),\\
n(A+B) + \frac{1}{4}(A+3B).
$$
By matching terms we get the following system of equations to solve,
$$
A+B = 0 => A = -B,\\
A+3B = 4 = 2 B => B=2 \wedge A=-2.
$$
This gives the sums,
$$
\frac{8}{\pi^2}\left\{\sum_n\frac{1}{n+1/4}-\sum_n\frac{1}{n+3/4}\right\}.
$$
This is a difference of diagma functions where the diagma function, defined through,
$$
\psi(x)=-\gamma+\sum_{n=0}^{\infty}\left(\frac{1}{n+1}-\frac{1}{n+x}\right),
$$
where $\gamma$ is the Euler-Mascheroni-constant. The sum can thus be written as:
$$
\frac{8}{\pi^2}\left\{\psi(3/4)-\psi(1/4)\right\}=-\frac{8}{\pi}.
$$
Now we turn our attention back to the last two terms of the system response, having this now reduced to the simple form:
$$
Signal(\tau)=\frac{-4}{\pi\kappa}\int_t^{t+\kappa}dt'\left[S_1(t')+C(t',\tau)\right],\\
=\frac{-4}{\pi\kappa}\left[\bar{S}_1+\bar{C}(\tau)\right].
$$
which is the main measurement. To get a measurement proportional to $\bar{S}_1$ independently from $\bar{C}(\tau)$ we need to block the second arm, measuring the sample with an excitation of
$$
I_{\text{shuttered}}(t)=I_1(t)N(t)M(t),
$$
giving the sample response:
$$
S_{\text{shuttered}}(t)=S_1(t)N(t)M(t),
$$
which translated to measureing:
$$
Background=\frac{-4}{\pi\kappa}\bar{S}_1.
$$
We now are interested in the background subtracted and normalized signal, i.e.
$$
\frac{Signal(\tau)-Background}{Background}=\bar{C}(\tau).
$$