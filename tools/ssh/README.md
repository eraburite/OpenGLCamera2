# tools/ssh/

受限网络下的 GitHub SSH-over-443 辅助配置。该目录只保存 SSH 配置片段，
不包含私钥或其他凭据。

## 文件

| 文件 | 说明 |
| --- | --- |
| `config` | `github-via-proxy` 主机别名：走 `ssh.github.com:443`，并由 `proxy_tunnel.py` 建立 HTTP CONNECT 隧道 |

## 用法

在仓库根目录执行：

```bash
ssh -F tools/ssh/config github-via-proxy
git -c core.sshCommand="ssh -F tools/ssh/config" push github-via-proxy main
```

若把 `config` 中的 `Host` 块复制到 `~/.ssh/config`，需把 `ProxyCommand` 里的
`tools/proxy_tunnel.py` 改为该脚本的绝对路径，否则 SSH 会从当前工作目录解析相对路径。

## 代理地址

`proxy_tunnel.py` 按以下顺序解析代理地址：

1. `CONNECT_PROXY_HOST` / `CONNECT_PROXY_PORT`
2. `CONNECT_PROXY_URL`
3. `HTTPS_PROXY` / `https_proxy`
4. `HTTP_PROXY` / `http_proxy`
5. 回退到 `http://127.0.0.1:60315`

支持带 Basic 认证的代理 URL（如 `http://user:pass@127.0.0.1:8080`）。
端口随环境变化，无需修改本目录文件。
