# Changes to xboxrecomp

The game builds against [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) at commit
`e71693bb389e604cefd2f39dc35cc18b1a8ff5c2` (v0.19.0) with `xboxrecomp.patch` on top: the changes made for
ESPN NFL 2K5 ([FOURTHDOWN](https://github.com/dennis48326/FOURTHDOWN)) and ESPN NHL 2K5
([CENTERICE](https://github.com/dennis48326/CENTERICE)), and this game's own (main README, "What this game needed").

The toolkit's licences (`LICENSE.xboxrecomp`, `NOTICE.xboxrecomp`, `LICENSES/`) cover the patch.
After changing the toolkit, make the patch again from its folder (`git add` new files first):

    git diff --binary HEAD > ../ncaa06/toolkit/xboxrecomp.patch
