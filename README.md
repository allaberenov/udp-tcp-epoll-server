
## **Asynchronous TCP/UDP Server**

This project implements a simple asynchronous server in C for GNU/Linux.
The server handles both TCP and UDP connections using non-blocking sockets and the `epoll` mechanism (no external libraries).

---

## **Requirements**

The server must:

### **1. Support TCP and UDP**

Listen on the same port for both protocols.

### **2. Use epoll**

Process all I/O asynchronously via:

* non-blocking sockets
* `epoll_wait()` event loop

### **3. Process messages**

* If a message **starts with `/`**, treat it as a command.
* Otherwise, **echo** the message back to the client (TCP and UDP).

### **Supported commands**

| Command     | Description                                                 |
| ----------- | ----------------------------------------------------------- |
| `/time`     | Return current date/time (`YYYY-MM-DD HH:MM:SS`)            |
| `/stats`    | Return total TCP connections and current active connections |
| `/shutdown` | Stop the server gracefully                                  |



## **Build & Run**

```bash
make # build app
make run # run server
```

To clean:

```bash
make clean
```
To install package use:
```
sudo dpkg -i epoll-server_1.0_amd64.deb

```

For manually starting server after installing type: 
```
sudo systemctl start epoll-server
```

To check status use:
```
systemctl status epoll-server

```

To delete app:
```
sudo apt remove epoll-server

```