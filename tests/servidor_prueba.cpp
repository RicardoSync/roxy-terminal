// Servidor SSH de una sola máquina para las pruebas: escucha en 127.0.0.1, en
// un puerto libre que escribe por la salida, y atiende cada conexión en un
// proceso. Sale cuando se cierra su entrada.
//
//   servidor_prueba CONTRASENA LLAVE_PUBLICA(base64) password|kbdint|2fa
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <arpa/inet.h>
#include <csignal>
#include <libssh/libssh.h>
#include <libssh/server.h>
#include <poll.h>
#include <pty.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static std::string clave, publica, modo;

static bool autenticar(ssh_session s)
{
    bool primero = false; // en 2fa, la contraseña ya acertada
    int preguntas = 0;
    const int metodos = modo == "kbdint" ? SSH_AUTH_METHOD_INTERACTIVE
                                         : SSH_AUTH_METHOD_PASSWORD | SSH_AUTH_METHOD_PUBLICKEY;
    ssh_set_auth_methods(s, metodos);
    while (ssh_message m = ssh_message_get(s)) {
        bool si = false, contestado = false;
        if (ssh_message_type(m) == SSH_REQUEST_AUTH) {
            const int sub = ssh_message_subtype(m);
            if (sub == SSH_AUTH_METHOD_PASSWORD && modo != "kbdint") {
                si = clave == ssh_message_auth_password(m);
                if (si && modo == "2fa") {
                    primero = true;
                    ssh_message_auth_set_methods(m, SSH_AUTH_METHOD_INTERACTIVE);
                    ssh_message_auth_reply_success(m, 1);
                    ssh_message_free(m);
                    continue;
                }
            } else if (sub == SSH_AUTH_METHOD_PUBLICKEY && !publica.empty()) {
                ssh_key k = nullptr;
                ssh_pki_import_pubkey_base64(publica.c_str(), SSH_KEYTYPE_ED25519, &k);
                if (ssh_key_cmp(k, ssh_message_auth_pubkey(m), SSH_KEY_CMP_PUBLIC) == 0) {
                    if (ssh_message_auth_publickey_state(m) == SSH_PUBLICKEY_STATE_NONE) {
                        ssh_message_auth_reply_pk_ok_simple(m);
                        contestado = true;
                    } else {
                        si = ssh_message_auth_publickey_state(m) == SSH_PUBLICKEY_STATE_VALID;
                    }
                }
                ssh_key_free(k);
            } else if (sub == SSH_AUTH_METHOD_INTERACTIVE && (modo == "kbdint" || primero)) {
                if (!ssh_message_auth_kbdint_is_response(m)) {
                    const char* p[] = {modo == "2fa" ? "Codigo: " : "Password: "};
                    char eco[] = {0};
                    ssh_message_auth_interactive_request(m, "", "", 1, p, eco);
                    ++preguntas;
                    contestado = true;
                } else {
                    const char* r = ssh_userauth_kbdint_getanswer(s, 0);
                    si = r && (modo == "2fa" ? std::string("123456") : clave) == r;
                }
            }
        }
        if (si)
            ssh_message_auth_reply_success(m, 0);
        else if (!contestado)
            ssh_message_reply_default(m);
        ssh_message_free(m);
        if (si)
            return true;
    }
    return false;
}

static void atender(ssh_session s)
{
    if (ssh_handle_key_exchange(s) != SSH_OK || !autenticar(s))
        return;
    ssh_channel canal = nullptr;
    winsize w {};
    bool listo = false;
    std::string sftp; // el programa, si se pidió SFTP en vez de una terminal
    while (!listo) {
        ssh_message m = ssh_message_get(s);
        if (!m)
            return;
        if (ssh_message_type(m) == SSH_REQUEST_CHANNEL_OPEN) {
            canal = ssh_message_channel_request_open_reply_accept(m);
        } else if (ssh_message_type(m) == SSH_REQUEST_CHANNEL && ssh_message_subtype(m) == SSH_CHANNEL_REQUEST_PTY) {
            w.ws_col = ssh_message_channel_request_pty_width(m);
            w.ws_row = ssh_message_channel_request_pty_height(m);
            ssh_message_channel_request_reply_success(m);
        } else if (ssh_message_type(m) == SSH_REQUEST_CHANNEL && ssh_message_subtype(m) == SSH_CHANNEL_REQUEST_SHELL) {
            ssh_message_channel_request_reply_success(m);
            listo = true;
        } else if (ssh_message_type(m) == SSH_REQUEST_CHANNEL && ssh_message_subtype(m) == SSH_CHANNEL_REQUEST_SUBSYSTEM
                   && std::getenv("ROXY_SFTP_SERVER")) {
            sftp = std::getenv("ROXY_SFTP_SERVER");
            ssh_message_channel_request_reply_success(m);
            listo = true;
        } else {
            ssh_message_reply_default(m);
        }
        ssh_message_free(m);
    }
    int pty;
    int par[2] = {-1, -1};
    if (!sftp.empty() && socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, par) != 0)
        return;
    const pid_t hijo = sftp.empty() ? forkpty(&pty, nullptr, nullptr, &w) : fork();
    if (hijo == 0 && !sftp.empty()) {
        dup2(par[1], 0);
        dup2(par[1], 1);
        if (const char* casa = std::getenv("ROXY_CASA"); !casa || chdir(casa) != 0)
            _exit(1);
        execl(sftp.c_str(), "sftp-server", nullptr);
        _exit(1);
    }
    if (!sftp.empty()) {
        close(par[1]);
        pty = par[0];
    }
    if (hijo == 0) {
        setenv("TERM", "xterm-256color", 1);
        setenv("PS1", "listo$ ", 1);
        unsetenv("HISTFILE");
        execlp("bash", "bash", "--norc", "--noprofile", "-i", nullptr);
        _exit(1);
    }
    static int elPty;
    elPty = pty;
    ssh_set_message_callback(s, [](ssh_session, ssh_message m, void*) {
        if (ssh_message_type(m) == SSH_REQUEST_CHANNEL && ssh_message_subtype(m) == SSH_CHANNEL_REQUEST_WINDOW_CHANGE) {
            winsize n {};
            n.ws_col = ssh_message_channel_request_pty_width(m);
            n.ws_row = ssh_message_channel_request_pty_height(m);
            ioctl(elPty, TIOCSWINSZ, &n);
            return 0;
        }
        return 1;
    }, nullptr);
    char b[16384];
    bool vivo = true;
    while (vivo && ssh_is_connected(s) && !ssh_channel_is_eof(canal)) {
        int n;
        while ((n = ssh_channel_read_nonblocking(canal, b, sizeof b, 0)) > 0)
            if (write(pty, b, size_t(n)) < 0)
                break;
        if (n == SSH_ERROR)
            break;
        pollfd p[2] = {{pty, POLLIN, 0}, {ssh_get_fd(s), POLLIN, 0}};
        poll(p, 2, 1000);
        if (p[0].revents) {
            const ssize_t r = read(pty, b, sizeof b);
            if (r <= 0)
                vivo = false;
            else
                ssh_channel_write(canal, b, uint32_t(r));
        }
    }
    kill(hijo, SIGHUP);
    ssh_channel_send_eof(canal);
    ssh_channel_close(canal);
    ssh_disconnect(s);
}

int main(int argc, char** argv)
{
    if (argc < 4)
        return 2;
    clave = argv[1];
    publica = argv[2];
    modo = argv[3];
    signal(SIGCHLD, SIG_IGN);
    prctl(PR_SET_PDEATHSIG, SIGTERM);
    const int oido = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    sockaddr_in d {};
    d.sin_family = AF_INET;
    d.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t n = sizeof d;
    if (bind(oido, reinterpret_cast<sockaddr*>(&d), n) < 0 || listen(oido, 8) < 0)
        return 1;
    getsockname(oido, reinterpret_cast<sockaddr*>(&d), &n);
    ssh_key identidad = nullptr;
    ssh_pki_generate(SSH_KEYTYPE_ED25519, 0, &identidad);
    std::printf("%d\n", ntohs(d.sin_port));
    std::fflush(stdout);
    for (;;) {
        pollfd p[2] = {{oido, POLLIN, 0}, {0, POLLIN, 0}};
        poll(p, 2, -1);
        if (p[1].revents)
            return 0;
        const int fd = accept(oido, nullptr, nullptr);
        if (fd < 0)
            continue;
        if (fork() == 0) {
            signal(SIGCHLD, SIG_DFL);
            prctl(PR_SET_PDEATHSIG, SIGTERM);
            close(oido);
            ssh_bind b = ssh_bind_new();
            const bool no = false;
            ssh_bind_options_set(b, SSH_BIND_OPTIONS_PROCESS_CONFIG, &no);
            ssh_key copia = ssh_key_dup(identidad);
            ssh_bind_options_set(b, SSH_BIND_OPTIONS_IMPORT_KEY, copia);
            ssh_session s = ssh_new();
            if (ssh_bind_accept_fd(b, s, fd) == SSH_OK)
                atender(s);
            _exit(0);
        }
        close(fd);
    }
}
