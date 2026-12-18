#pragma once
#include "contact.h"

// AVL tree sorted by (contact.start, contact.id).
class IntervalTree
{
private:
    struct Node
    {
        Contact data;
        Node* left;
        Node* right;
        int height;
        int maxEnd; // Greatest end time in this entire subtree
    };

    Node* root = nullptr;
    int count = 0;
    long long rotationCount = 0;

    static bool lessKey(const Contact& a, const Contact& b)
    {
        if (a.start != b.start)
            return a.start < b.start;
        return a.id < b.id;
    }

    static int heightOf(const Node* node)
    {
        return node ? node->height : 0;
    }

    static int balance(const Node* node)
    {
        if (!node)
            return 0;
        return heightOf(node->left) - heightOf(node->right);
    }

    // The children already have correct height and maxEnd values.
    static void update(Node* node)
    {
        int leftHeight = heightOf(node->left);
        int rightHeight = heightOf(node->right);

        node->height = 1 + (leftHeight > rightHeight
                            ? leftHeight : rightHeight);

        node->maxEnd = node->data.end;

        if (node->left && node->left->maxEnd > node->maxEnd)
            node->maxEnd = node->left->maxEnd;
        if (node->right && node->right->maxEnd > node->maxEnd)
            node->maxEnd = node->right->maxEnd;
    }

    Node* rotateLeft(Node* x)
    {
        Node* y = x->right;
        Node* middle = y->left;

        // Promote y. Preserve the subtree between x and y.
        y->left = x;
        x->right = middle;

        // Update the lower node before its new parent.
        update(x);
        update(y);
        rotationCount++;
        return y;
    }

    Node* rotateRight(Node* y)
    {
        Node* x = y->left;
        Node* middle = x->right;

        x->right = y;
        y->left = middle;

        update(y);
        update(x);
        rotationCount++;
        return x;
    }

    Node* rebalance(Node* node)
    {
        update(node);
        int bf = balance(node);

        if (bf > 1)
        {
            // LR requires a preliminary left rotation on the child.
            if (balance(node->left) < 0)
                node->left = rotateLeft(node->left);
            return rotateRight(node);
        }

        if (bf < -1)
        {
            // RL requires a preliminary right rotation on the child.
            if (balance(node->right) > 0)
                node->right = rotateRight(node->right);
            return rotateLeft(node);
        }

        return node;
    }

    Node* insertNode(Node* node, const Contact& c, bool& inserted)
    {
        if (node == nullptr)
        {
            Node* fresh = new Node{c, nullptr, nullptr, 1, c.end};
            inserted = true;
            return fresh;
        }

        if (lessKey(c, node->data))
            node->left = insertNode(node->left, c, inserted);
        else if (lessKey(node->data, c))
            node->right = insertNode(node->right, c, inserted);
        else
            return node; // Duplicate composite key

        if (!inserted)
            return node;
        return rebalance(node);
    }

    static Node* smallest(Node* node)
    {
        while (node->left != nullptr)
            node = node->left;
        return node;
    }

    Node* removeNode(Node* node, const Contact& key, bool& removed)
    {
        if (node == nullptr)
            return nullptr;

        if (lessKey(key, node->data))
            node->left = removeNode(node->left, key, removed);
        else if (lessKey(node->data, key))
            node->right = removeNode(node->right, key, removed);
        else
        {
            removed = true;

            // Leaf or one child: reconnect the surviving subtree.
            if (!node->left || !node->right)
            {
                Node* child = node->left ? node->left : node->right;
                delete node;
                return child;
            }

            // Two children: use the smallest contact in the right subtree.
            Contact successor = smallest(node->right)->data;
            node->data = successor;

            bool successorRemoved = false;
            node->right = removeNode(node->right, successor, successorRemoved);
        }

        if (!removed)
            return node;
        return rebalance(node);
    }

    static void destroy(Node* node)
    {
        if (!node)
            return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    // Diagnostic only. Recompute the actual height, maximum end and count.
    // lower and upper describe the allowed key range for this subtree.
    static bool checkNode(const Node* node,
                          const Contact* lower, const Contact* upper,
                          int& actualHeight, int& actualMax, int& actualCount)
    {
        if (!node)
        {
            actualHeight = 0;
            actualMax = -1;
            actualCount = 0;
            return true;
        }

        if (!valid(node->data))
            return false;
        if (lower && !lessKey(*lower, node->data))
            return false;
        if (upper && !lessKey(node->data, *upper))
            return false;

        int lh, rh, lm, rm, lc, rc;
        if (!checkNode(node->left, lower, &node->data, lh, lm, lc)
            || !checkNode(node->right, &node->data, upper, rh, rm, rc))
            return false;

        actualHeight = 1 + (lh > rh ? lh : rh);
        actualMax = node->data.end;
        if (lm > actualMax)
            actualMax = lm;
        if (rm > actualMax)
            actualMax = rm;
        actualCount = 1 + lc + rc;

        return lh - rh >= -1 && lh - rh <= 1
            && actualHeight == node->height
            && actualMax == node->maxEnd;
    }

public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool insert(const Contact& c)
    {
        if (!valid(c))
            return false;
        bool inserted = false;
        root = insertNode(root, c, inserted);
        if (inserted)
            count++;
        return inserted;
    }

    bool search(const Contact& key) const
    {
        const Node* current = root;
        while (current != nullptr)
        {
            if (sameKey(current->data, key))
                return true;
            if (lessKey(key, current->data))
                current = current->left;
            else
                current = current->right;
        }
        return false;
    }

    bool conflict(const Contact& q) const
    {
        if (q.start < 0 || q.start >= q.end)
            return false;

        const Node* current = root;
        while (current != nullptr)
        {
            if (overlaps(current->data, q))
                return true;

            // The left subtree is worth checking only if something there
            // ends after the query begins. Otherwise search right.
            if (current->left && current->left->maxEnd > q.start)
                current = current->left;
            else
                current = current->right;
        }
        return false;
    }

    bool cancel(const Contact& key)
    {
        bool removed = false;
        root = removeNode(root, key, removed);
        if (removed)
            count--;
        return removed;
    }

    // Build an empty tree in input order using AVL insertion.
    bool bulkLoad(const Contact* records, int n)
    {
        if (root != nullptr || records == nullptr || n <= 0)
            return false;

        for (int i = 0; i < n; i++)
        {
            if (!valid(records[i]))
                return false;
        }

        // If a duplicate is discovered, discard the partial batch.
        long long oldRotations = rotationCount;
        for (int i = 0; i < n; i++)
        {
            if (!insert(records[i]))
            {
                destroy(root);
                root = nullptr;
                count = 0;
                rotationCount = oldRotations;
                return false;
            }
        }
        return true;
    }

    int size() const
    {
        return count;
    }

    int treeHeight() const
    {
        return heightOf(root);
    }

    long long rotations() const
    {
        return rotationCount;
    }

    // Helpers for tests and viva demonstrations.
    bool rootContact(Contact& result) const
    {
        if (!root)
            return false;
        result = root->data;
        return true;
    }

    int rootMaxEnd() const
    {
        return root ? root->maxEnd : -1;
    }

    bool checkInvariants() const
    {
        int h, m, c;
        return checkNode(root, nullptr, nullptr, h, m, c) && c == count;
    }

    ~IntervalTree()
    {
        destroy(root);
    }
};
