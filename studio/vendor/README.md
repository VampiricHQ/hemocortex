# Vampiric Web runtime

Studio uses [Vampiric Web 0.0.4](https://github.com/VampiricHQ/web/tree/76c8b1278d46788b52869556d353580c475a3278/framework) under its [MIT license](LICENSE). The table editor and [backend mode](../backend/README.md) share these two Blood workspace packages. The manifests include runtime dependencies and omit the framework test workspace.

Three files come from [Web 0.0.18](https://github.com/VampiricHQ/web/tree/33c5610cc0d04b82d63c32e568999ee1061a9ec2/framework). Studio uses the [AVIF reader](vamp_web/avif.blood) to inspect still images. [Form controls](vamp_web/form_control.blood) support native validation and the [job worker](vamp_server/job_worker.blood) uses Hemocortex-compatible SQL to check job claims.

Set `WEB` to a local Vampiric Web checkout with both revisions. From the Hemocortex root, verify each vendored source file.

```sh
for package in web server; do
  for file in studio/vendor/vamp_"$package"/*.blood; do
    name=$(basename "$file")
    case "$package/$name" in
      */package.blood) continue ;;
      web/avif.blood|web/form_control.blood|server/job_worker.blood)
        rev=33c5610cc0d04b82d63c32e568999ee1061a9ec2 ;;
      *) rev=76c8b1278d46788b52869556d353580c475a3278 ;;
    esac
    git -C "$WEB" show "$rev:framework/$package/$name" | cmp - "$file" || exit 1
  done
done
```

Upgrade both packages together. Review the manifests, update the revisions and license, and run the [Studio checks](../README.md#checks).
