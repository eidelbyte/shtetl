# The recipe format: questions for the author

## Does a foundation read the repository at every build?

A container keeps to its flattened recipe. A foundation is different:
each build compiles FreeBSD again from its recipe. Adding a patch to
the recipe and building is how a patch is meant to arrive, and it is
how foundations work today.

Recommended: yes, every build reads the repository. A foundation then
has no quiz, since a build at night has nobody to answer it.

## Do we drop the default recipe?

Today shtetl.conf holds the machine's settings and also a default
recipe that is silently merged into every other. A shared recipe then
means something different on each machine, and its rules are a good
part of the guide.

Recommended: drop it. shtetl.conf keeps only settings, and a recipe
that wants something common imports it.
