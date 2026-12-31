# Vampiric Web runtime

Studio uses [Vampiric Web 0.0.3](https://github.com/VampiricHQ/web/tree/c0b161c4f83bc747e1df9de609d126e171fc5bc4/framework) under its [MIT license](LICENSE). Like the standalone example apps, it builds the runtime as local Blood workspace packages. The included files cover the listener, request guard, routes, middleware, profiles and their dependencies. Studio uses the framework directly in [its server](../http.blood) and [application](../config/routes.blood).

The package manifests retain runtime dependencies for this subset and omit the framework test workspace. The Blood sources, including the [static page planner](vamp_web/static_site.blood), are unmodified copies from the linked revision with one exception. The [AVIF container reader](vamp_web/avif.blood) comes from [Web's image support](https://github.com/VampiricHQ/web/blob/413b9cd202ada571fe5d36111d7380c5251d1b1e/framework/web/avif.blood). Its Git blob ID is pinned below. Keeping the packages together in the workspace resolves sibling dependencies with Blood 0.0.24.

To verify the source against a local Vampiric Web checkout, set `WEB` to its absolute path and run from the Hemocortex root.

```sh
rev=c0b161c4f83bc747e1df9de609d126e171fc5bc4
avif=4c4c5677c0e978aacadd4d9d3120fc842154ba77
for package in web server; do
  for file in studio/vendor/vamp_"$package"/*.blood; do
    name=$(basename "$file")
    [ "$name" = package.blood ] && continue
    if [ "$package/$name" = web/avif.blood ]; then
      git -C "$WEB" cat-file blob "$avif" | cmp - "$file" || exit 1
      continue
    fi
    git -C "$WEB" show "$rev:framework/$package/$name" | cmp - "$file" || exit 1
  done
done
```

Upgrade both packages together. Review the manifests, update the revision and license, and run the [Studio checks](../README.md#checks).
