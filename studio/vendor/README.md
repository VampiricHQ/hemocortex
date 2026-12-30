# Vampiric Web runtime

Studio uses [Vampiric Web 0.0.3](https://github.com/VampiricHQ/web/tree/c0b161c4f83bc747e1df9de609d126e171fc5bc4/framework) under its [MIT license](LICENSE). Like the standalone example apps, it builds the runtime as local Blood workspace packages. The included files cover the listener, request guard, routes, middleware, profiles and their dependencies. Studio uses the framework directly in [its server](../http.blood) and [application](../config/routes.blood).

The package manifests retain runtime dependencies for this subset and omit the framework test workspace. The Blood sources, including the [static page planner](vamp_web/static_site.blood), are unmodified copies from the linked revision. Keeping the packages together in the workspace resolves sibling dependencies with Blood 0.0.24.

To verify the source against a local Vampiric Web checkout, set `WEB` to its absolute path and run from the Hemocortex root.

```sh
rev=c0b161c4f83bc747e1df9de609d126e171fc5bc4
for package in web server; do
  for file in studio/vendor/vamp_"$package"/*.blood; do
    name=$(basename "$file")
    [ "$name" = package.blood ] && continue
    git -C "$WEB" show "$rev:framework/$package/$name" | cmp - "$file" || exit 1
  done
done
```

Upgrade both packages together. Review the manifests, update the revision and license, and run the [Studio checks](../README.md#checks).
