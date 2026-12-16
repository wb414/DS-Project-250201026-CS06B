#pragma once
#include "contact.h"

class LinkedList
{
private:

    struct Node
    {
        Contact data;
        Node* next;
    };

    Node* head = nullptr;

public:

    LinkedList() = default;

    LinkedList(const LinkedList&) = delete;
    LinkedList& operator=(const LinkedList&) = delete;

    bool search(const Contact& key) const
    {
        Node* temp = head;

        while (temp != nullptr)
        {
            if (sameKey(temp->data, key))
                return true;

            temp = temp->next;
        }

        return false;
    }

    bool insert(const Contact& c)
    {
        if (!valid(c) || search(c))
            return false;

        head = new Node{c, head};

        return true;
    }

    bool conflict(const Contact& q) const
    {
        if (q.start < 0 || q.start >= q.end)
            return false;

        Node* temp = head;

        while (temp != nullptr)
        {
            if (overlaps(temp->data, q))
                return true;

            temp = temp->next;
        }

        return false;
    }

    bool cancel(const Contact& key)
    {
        Node* temp = head;
        Node* previous = nullptr;

        while (temp != nullptr)
        {
            if (sameKey(temp->data, key))
            {
                if (previous == nullptr)
                    head = temp->next;
                else
                    previous->next = temp->next;

                delete temp;

                return true;
            }

            previous = temp;
            temp = temp->next;
        }

        return false;
    }

    ~LinkedList()
    {
        while (head != nullptr)
        {
            Node* temp = head;
            head = head->next;
            delete temp;
        }
    }
};
