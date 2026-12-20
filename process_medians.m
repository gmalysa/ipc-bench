path_prefix = "data/ryzen-single";

modes = ["m", "p", "t", "x", "c"];
labels = {'shm atomic ipc', 'sockpair ipc', 'shm atomic threads', 'sema threads', 'condvar threads'};

medians = [];

sizes = [64, 128, 256, 512, 1024, 2048, 4096, 8192];

for c_size = sizes
  c_size
  size_medians = [];
  for m = 1:size(modes, 2)
    d = strcat(path_prefix, "/", sprintf("%d", c_size), "/mode_", modes(m), "/");

    files = ls(d);
    local_medians = zeros(1, size(files, 1));
    for i = 1:size(files, 1)
      data = csvread(strcat(d, files(i, :)));
      local_medians(1, i) = median(sort(data));
    end
    size_medians = [size_medians; mean(local_medians)];
  end
  medians = [medians, size_medians];
end

% Table of avg p50 times for each trial, in order of modes from size=64 on top
% to size=8192 on bottom
medians'

% esimate solutions to y=mx+b for all observed values at once
% Y=X[m b]' is solved with X \ Y, this has the bonus of doing
% parallel solves when Y is a matrix but X is a vector, so each column
% of the result is the solution for one column of Y
Y = medians';
X = [sizes', ones(length(sizes), 1)];
linear_regression = X \ Y
Ystar = X*linear_regression;

% R^2 values
errsq = (Y - Ystar).^2;
S = (Y - repmat(mean(Y), 8, 1)).^2;
Rsq = 1 - sum(errsq) ./ sum(S)

colors = [
"#1b9e77";
"#d95f02";
"#7570b3";
"#e7298a";
"#66a61e";
];

figure(1); clf;
hold on;
handles = zeros(2, length(modes));
for i = 1:length(modes)
  handles(1, i) = plot(sizes, Y(:, i), 'Color', colors(i,:), 'LineWidth', 2);
  handles(2, i) = plot(sizes, Ystar(:, i), 'Color', colors(i,:), 'LineWidth', 2, 'LineStyle', ':');
end
L = legend(handles(1, :), labels, 'Location', 'southeast');
set(L, 'FontSize', 13);
grid on; grid minor;
title('Data Size vs. Iteration time per IPC, real vs estimated', 'FontSize', 16);
xlabel('Data size (bytes)', 'FontSize', 14);
ylabel('Iteration time (ns)', 'FontSize', 14);
