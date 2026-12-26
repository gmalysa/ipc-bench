function [ mean_ipc, mean_proc, sleep_lr, sleep_rl ] = parse_data(m_left, m_right, percentile)

% First, find a point of reference for when synchronization finished
% and both sides were actually running and processing data
if m_left(1,1) - m_right(1,1) < 0
	left = m_right;
	right = m_left(:,2:end);
else
	left = m_left;
	right = m_right(:,2:end);
end

% Now left sleep time preceeds right in the same column,
% and right matches the next column
sleep_lr = right(2, :) - left(1, 1:end-1);
sleep_rl = left(2, 2:end) - right(1, :);
proc_left = left(1, 2:end) - left(1, 1:end-1);
proc_right = right(1, 2:end) - right(1, 1:end-1);

% Take the average of both threads percentile time
sslr = sort(sleep_lr);
ssrl = sort(sleep_rl);
idx = round(length(sleep_lr) * percentile / 100);
if idx == 0
	idx = 1;
end

mean_ipc = (sslr(idx) + ssrl(idx)) / 2;
mean_proc = (median(sort(proc_left)) + median(sort(proc_right))) / 2;

end
