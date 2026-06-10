# Chủ đề 5: Database Deadlock (Hybrid)

## Deadlock trong Hệ Cơ Sở Dữ Liệu

Trong các hệ quản trị cơ sở dữ liệu, deadlock là một hiện tượng phổ biến phát sinh từ cơ chế kiểm soát đồng thời (concurrency control), đặc biệt khi sử dụng các kỹ thuật khóa như **Two-Phase Locking (2PL)**.

Trong mô hình này, mỗi transaction phải acquire các lock cần thiết trước khi thực hiện thao tác trên dữ liệu và chỉ được giải phóng lock sau khi hoàn tất giai đoạn thực thi. Khi nhiều transaction cùng truy cập và cập nhật các bản ghi dữ liệu theo các thứ tự khác nhau, xung đột khóa có thể xảy ra, dẫn đến tình huống mà mỗi transaction đang giữ một tập tài nguyên và đồng thời chờ tài nguyên do transaction khác nắm giữ, hình thành một vòng chờ (**circular wait**) — đây chính là deadlock.

Ví dụ điển hình là hai transaction `T1` và `T2`, trong đó `T1` khóa bản ghi `R1` và sau đó yêu cầu `R2`, trong khi `T2` đã khóa `R2` và lại yêu cầu `R1`. Nếu không có cơ chế can thiệp, cả hai transaction sẽ bị block vô thời hạn.

Để giải quyết vấn đề này, các hệ thống thực tế như **MySQL (InnoDB engine)** và **PostgreSQL** không cố gắng ngăn chặn hoàn toàn deadlock (do chi phí quá lớn và ảnh hưởng đến concurrency), mà thay vào đó sử dụng cơ chế phát hiện (**deadlock detection**) kết hợp với phục hồi (**recovery**).

Cụ thể, hệ thống sẽ xây dựng một cấu trúc tương tự **wait-for graph** để theo dõi quan hệ chờ giữa các transaction. Khi một transaction bị block trong quá trình acquire lock, hệ thống sẽ kiểm tra xem có tồn tại chu trình trong đồ thị chờ hay không. Nếu phát hiện deadlock, hệ thống sẽ chọn một transaction làm “victim” và thực hiện rollback, giải phóng toàn bộ các lock mà transaction đó đang giữ, từ đó phá vỡ vòng chờ và cho phép các transaction khác tiếp tục thực thi.

Tuy nhiên, việc rollback cũng đi kèm với chi phí, bao gồm việc mất công việc đã thực hiện và khả năng phải thực thi lại transaction từ đầu. Do đó, việc lựa chọn victim thường dựa trên các tiêu chí như chi phí rollback thấp nhất, số lượng lock đang giữ, hoặc thời gian thực thi của transaction.

Ngoài ra, để giảm overhead của việc phát hiện deadlock liên tục, một số hệ thống còn kết hợp thêm cơ chế timeout, trong đó transaction sẽ bị hủy nếu chờ quá lâu mà không cần kiểm tra chu trình.

Đề tài này yêu cầu sinh viên không chỉ mô phỏng các tình huống deadlock trong môi trường database mà còn phân tích sâu các quyết định thiết kế trong hệ thống thực tế, đặc biệt là trade-off giữa hiệu năng (**throughput**), độ trễ (**latency**) và chi phí rollback. Thông qua đó, sinh viên sẽ hiểu rõ rằng deadlock trong database không chỉ là một vấn đề lý thuyết, mà là một bài toán thực tiễn cần các giải pháp mang tính cân bằng và thực dụng.

## Yêu Cầu Mô Phỏng

Sinh viên cần mô phỏng hệ thống transaction sử dụng cơ chế khóa hai pha (**Two-Phase Locking – 2PL**), trong đó mỗi transaction phải acquire tất cả các lock trước khi release bất kỳ lock nào.

Nhóm cần tạo ra các tình huống deadlock giữa các transaction và triển khai cơ chế phát hiện và rollback để xử lý. Khi rollback xảy ra, transaction phải giải phóng toàn bộ lock và có thể được khởi động lại.

## Metrics Cần Đo

Các metric cần đo bao gồm:

- **Number of rollbacks** – số lần transaction bị rollback.
- **Completion time** – thời gian hoàn thành trung bình của transaction.
- **Throughput** – số transaction hoàn thành thành công.

Sinh viên cần liên hệ với cách các hệ quản trị như **MySQL** hoặc **PostgreSQL** xử lý deadlock trong thực tế.

## Tóm Tắt Yêu Cầu

### 1. Simulate Transaction

Transaction:

- `lock` (`X-lock`)
- `unlock`

Implement basic **2PL**.

### 2. Tạo Deadlock

- Có ít nhất 2 transaction.
- Mỗi transaction giữ 1 resource và chờ resource khác.

### 3. Detection + Rollback

- Detect deadlock.
- Rollback transaction:
  - Release toàn bộ lock.
  - Restart transaction.

### 4. Metrics

- Số lần rollback.
- Số transaction hoàn thành.
- Thời gian completion.

### 5. Liên Hệ Thực Tế

Phân tích:

- MySQL hoặc PostgreSQL.
- Họ dùng detection hay timeout?

## Sample Dataset

```csv
time,txn_id,action,resource_id,lock_type
0,T1,lock,R1,X
1,T2,lock,R2,X
2,T1,lock,R2,X
3,T2,lock,R1,X
```

```text
Lock_type: X = exclusive
```
